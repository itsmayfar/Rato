#pragma once

// ---- Store settings: fill these in once the RATO product exists on Gumroad ----
// Product ID: Gumroad > your product > Content > License key block (shown there),
//             or ask Claude to read it from the product page.
#define RATO_GUMROAD_PRODUCT_ID "dbU6jdcBpkR_bpJov3JOTA=="
// Public product page where people can buy RATO
#define RATO_BUY_URL "https://mayfar.gumroad.com/l/oeilii"

namespace rato::licensing
{
    constexpr int maxActivations = 5;   // computers per license key
    constexpr int recheckDays = 30;     // silent background re-check (refunds / chargebacks)
}
