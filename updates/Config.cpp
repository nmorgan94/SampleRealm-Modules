// What cmake/Updates.cmake defines: the plugin's names, and the UPDATE_URL it was configured with
namespace updates::config
{
    constexpr std::string_view companyName { SAMPLEREALM_COMPANY_NAME };
    constexpr std::string_view productName { SAMPLEREALM_PRODUCT_NAME };
    constexpr std::string_view updateUrl { SAMPLEREALM_UPDATE_URL };

    static_assert (isPlainName (companyName), "COMPANY_NAME names the folder the check is kept in, so it must be plain ASCII without any of \" \\ / : * ? < > |");
    static_assert (isPlainName (productName), "PRODUCT_NAME names the file the check is kept in, so it must be plain ASCII without any of \" \\ / : * ? < > |");
}
