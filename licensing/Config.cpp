// What cmake/Licensing.cmake defines: the plugin's names, and the LICENCE_KEYS and ACTIVATION_URL it was configured with
namespace licensing::config
{
    constexpr std::string_view companyName { SAMPLEREALM_COMPANY_NAME };
    constexpr std::string_view productName { SAMPLEREALM_PRODUCT_NAME };
    constexpr std::string_view activationUrl { SAMPLEREALM_ACTIVATION_URL };
    constexpr std::string_view licenceKeys { SAMPLEREALM_LICENCE_KEYS };

    static_assert (isPlainName (companyName), "COMPANY_NAME names the salt and the licence's folder, so it must be plain ASCII without any of \" \\ / : * ? < > |");
    static_assert (isPlainName (productName), "PRODUCT_NAME names the salt and the licence file, so it must be plain ASCII without any of \" \\ / : * ? < > |");

    constexpr std::size_t keyCount = licenceKeys.empty() ? 0 : std::ranges::count (licenceKeys, ',') + 1;

    // A key that isn't <keyId>:<publicKey> doesn't compile
    constexpr std::array<TrustedKey, keyCount> trustedKeys = []
    {
        std::array<TrustedKey, keyCount> keys {};
        auto rest = licenceKeys;

        for (auto& key : keys)
        {
            const auto text = rest.substr (0, rest.find (','));
            rest.remove_prefix (std::min (rest.size(), text.size() + 1));
            key = trustedKeyFromText (text).value();
        }

        return keys;
    }();
}
