#include "LicenseManager.h"
#include "LicenseConfig.h"

namespace rato
{
namespace
{
    const char* const salt = "RATO-by-MAYFAR-2026";

    // Stable across plugin updates, macOS updates and renaming the computer.
    juce::String machineFingerprint()
    {
        return juce::SystemStats::getLogonName() + "|" + juce::SystemStats::getFullUserName();
    }

    // Fingerprint used by RATO 1.2 - 1.5.1 (it included the macOS version, so a macOS
    // update would have dropped the activation). Still accepted, then upgraded on load.
    juce::String legacyFingerprint()
    {
        return juce::SystemStats::getComputerName() + "|" + juce::SystemStats::getLogonName()
             + "|" + juce::SystemStats::getOperatingSystemName();
    }
}

LicenseManager::LicenseManager() { load(); }

bool LicenseManager::isStoreConfigured() { return juce::String (RATO_GUMROAD_PRODUCT_ID).isNotEmpty(); }

juce::File LicenseManager::getLicenseFile()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
               .getChildFile ("MAYFAR").getChildFile ("RATO").getChildFile ("license.xml");
}

juce::File LicenseManager::getBackupFile()
{
    return juce::File::getSpecialLocation (juce::File::userMusicDirectory)
               .getChildFile ("RATO").getChildFile (".license-backup.xml");
}

juce::String LicenseManager::checksum (const juce::String& key, const juce::String& mail) const
{
    const auto text = key + "|" + mail + "|" + machineFingerprint() + "|" + salt;
    return juce::SHA256 (text.toUTF8()).toHexString();
}

void LicenseManager::load()
{
    for (const auto& file : { getLicenseFile(), getBackupFile() })
    {
        auto xml = juce::XmlDocument::parse (file);
        if (xml == nullptr)
            continue;
        const auto key  = xml->getStringAttribute ("key");
        const auto mail = xml->getStringAttribute ("email");
        const auto check = xml->getStringAttribute ("check");
        const auto legacy = juce::SHA256 ((key + "|" + mail + "|" + legacyFingerprint() + "|" + salt).toUTF8()).toHexString();
        if (key.isNotEmpty() && (check == checksum (key, mail) || check == legacy))
        {
            licenseKey = key;
            email = mail;
            lastCheckMs = xml->getStringAttribute ("lastCheck").getLargeIntValue();
            activated = true;
            // upgrade a legacy fingerprint, and rewrite whichever copy was missing
            if (check == legacy || ! getLicenseFile().existsAsFile() || ! getBackupFile().existsAsFile())
                save();
            return;
        }
    }
}

void LicenseManager::save() const
{
    if (! activated)
    {
        getLicenseFile().deleteFile();
        getBackupFile().deleteFile();
        return;
    }
    juce::XmlElement xml ("RATOLicense");
    xml.setAttribute ("key", licenseKey);
    xml.setAttribute ("email", email);
    xml.setAttribute ("lastCheck", juce::String (lastCheckMs));
    xml.setAttribute ("check", checksum (licenseKey, email));
    for (const auto& file : { getLicenseFile(), getBackupFile() })
    {
        file.getParentDirectory().createDirectory();
        xml.writeTo (file);
    }
}

LicenseManager::VerifyResult LicenseManager::verify (const juce::String& key, bool incrementUses)
{
    VerifyResult r;
    int status = 0;
    const auto url = juce::URL ("https://api.gumroad.com/v2/licenses/verify")
                         .withParameter ("product_id", RATO_GUMROAD_PRODUCT_ID)
                         .withParameter ("license_key", key.trim())
                         .withParameter ("increment_uses_count", incrementUses ? "true" : "false");

    auto stream = url.createInputStream (juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inPostData)
                                             .withConnectionTimeoutMs (15000)
                                             .withStatusCode (&status));
    if (stream == nullptr)
    {
        r.networkError = true;
        r.message = "Could not reach the activation server. Check your internet connection and try again.";
        return r;
    }

    const auto json = juce::JSON::parse (stream->readEntireStreamAsString());
    if (! json.isObject() || ! json.hasProperty ("success"))
    {
        // not a Gumroad answer at all (captive portal, proxy, outage page): never treat this as a bad key
        r.networkError = true;
        r.message = "The activation server is not responding. Try again in a minute.";
        return r;
    }
    if (! (bool) json["success"])
    {
        r.networkError = (status >= 500 || status == 0 || status == 429);
        r.revoked = (status == 404);   // Gumroad: this key does not exist for this product
        r.message = r.networkError ? juce::String ("The activation server is not responding. Try again in a minute.")
                                   : juce::String ("This license key is not valid for RATO. Check it and try again.");
        return r;
    }

    const auto purchase = json["purchase"];
    if ((bool) purchase["refunded"] || (bool) purchase["chargebacked"] || (bool) purchase["disputed"])
    {
        r.message = "This purchase was refunded or disputed, so the key is no longer active.";
        r.revoked = true;
        return r;
    }

    r.ok = true;
    r.uses = (int) json["uses"];
    r.email = purchase["email"].toString();
    return r;
}

void LicenseManager::activate (const juce::String& key)
{
    if (busy.exchange (true))
        return;

    if (! isStoreConfigured())
    {
        busy = false;
        statusMessage = "Activation opens when RATO goes on sale.";
        sendChangeMessage();
        return;
    }

    statusMessage = "Checking your license...";
    sendChangeMessage();

    auto keepAlive = std::make_shared<juce::SharedResourcePointer<LicenseManager>>();   // survives closing every RATO window
    juce::Thread::launch ([this, key, keepAlive]
    {
        auto check = verify (key, false);
        if (check.ok && check.uses >= licensing::maxActivations)
        {
            check.ok = false;
            check.message = "This key is already active on " + juce::String (licensing::maxActivations)
                          + " computers. Contact MAYFAR to reset it.";
        }
        if (check.ok)
            check = verify (key, true);

        juce::MessageManager::callAsync ([this, key, check, keepAlive]
        {
            busy = false;
            if (check.ok)
            {
                licenseKey = key.trim();
                email = check.email;
                lastCheckMs = juce::Time::currentTimeMillis();
                activated = true;
                save();
                statusMessage = "RATO is activated. Thank you for your support!";
            }
            else
            {
                statusMessage = check.message;
            }
            sendChangeMessage();
        });
    });
}

void LicenseManager::deactivate()
{
    activated = false;
    licenseKey.clear();
    email.clear();
    save();
    statusMessage = "RATO is deactivated on this computer.";
    sendChangeMessage();
}

void LicenseManager::recheckIfDue()
{
    if (! activated || ! isStoreConfigured() || busy.load())
        return;

    const auto dueMs = (juce::int64) licensing::recheckDays * 24 * 60 * 60 * 1000;
    if (juce::Time::currentTimeMillis() - lastCheckMs < dueMs)
        return;

    busy = true;
    const auto key = licenseKey;
    auto keepAlive = std::make_shared<juce::SharedResourcePointer<LicenseManager>>();
    juce::Thread::launch ([this, key, keepAlive]
    {
        const auto check = verify (key, false);
        juce::MessageManager::callAsync ([this, check, keepAlive]
        {
            busy = false;
            if (check.ok)
                lastCheckMs = juce::Time::currentTimeMillis();
            else if (check.revoked)
                activated = false;            // Gumroad clearly says: refunded, disputed or unknown key
            else
                return;                       // offline or an unclear answer: keep working, try again next time
            save();
            sendChangeMessage();
        });
    });
}
} // namespace rato
