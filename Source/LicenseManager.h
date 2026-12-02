#pragma once

#include <juce_events/juce_events.h>
#include <juce_cryptography/juce_cryptography.h>
#include <atomic>

namespace rato
{
// Shared by every RATO instance in the process. Activation is checked online against
// the Gumroad license API once, then stored locally (tied to this computer).
class LicenseManager : public juce::ChangeBroadcaster
{
public:
    LicenseManager();

   #if RATO_SNAPSHOT_TOOL
    bool isActivated() const noexcept      { return true; }   // screenshots and videos show the full version
   #else
    bool isActivated() const noexcept      { return activated.load(); }
   #endif
    bool isBusy() const noexcept           { return busy.load(); }
    juce::String getEmail() const          { return email; }
    juce::String getStatusMessage() const  { return statusMessage; }

    // Asynchronous; listeners are notified on the message thread when done.
    void activate (const juce::String& licenseKey);
    void deactivate();
    void recheckIfDue();

    static bool isStoreConfigured();

private:
    struct VerifyResult { bool ok = false; bool networkError = false; bool revoked = false; int uses = 0; juce::String email, message; };
    static VerifyResult verify (const juce::String& key, bool incrementUses);

    void load();
    void save() const;
    juce::String checksum (const juce::String& key, const juce::String& mail) const;
    static juce::File getLicenseFile();
    static juce::File getBackupFile();   // second copy, restores the activation if the main file disappears

    std::atomic<bool> activated { false }, busy { false };
    juce::String licenseKey, email, statusMessage;
    juce::int64 lastCheckMs = 0;
};
} // namespace rato
