#include "LicenceFixtures.h"

using namespace licensing;

//==============================================================================
TEST_CASE ("A trusted key is read as LICENCE_KEYS lists it, and anything else is refused", "[licence]")
{
    const std::string keyId { "00000000000000aa" };
    const std::string publicKey (64, 'a');
    const auto text = keyId + ":" + publicKey;

    const auto key = trustedKeyFromText (text);
    REQUIRE (key.has_value());
    CHECK (key->keyId == keyId);
    CHECK (key->publicKey == publicKeyFromHex (publicKey));

    const auto noColon = keyId + publicKey;
    const auto shortKeyId = "00aa:" + publicKey;
    const auto shortPublicKey = keyId + ":" + publicKey.substr (1);
    const auto notHex = keyId + ":" + std::string (64, 'g');

    CHECK_FALSE (trustedKeyFromText ("").has_value());
    CHECK_FALSE (trustedKeyFromText (noColon).has_value());
    CHECK_FALSE (trustedKeyFromText (shortKeyId).has_value());
    CHECK_FALSE (trustedKeyFromText (shortPublicKey).has_value());
    CHECK_FALSE (trustedKeyFromText (notHex).has_value());
}
