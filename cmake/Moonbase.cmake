# A plugin licensed through Moonbase (moonbase.sh): Moonbase's own JUCE module and its panel, and the
# moonbase module here, which is the plugin's side of it. Only for a build that is licensed, so
# SampleRealm.cmake doesn't include this.
#
# Usage (from the top-level CMakeLists.txt, AFTER juce_add_plugin and SampleRealm.cmake):
#     include(${SampleRealm-Modules_SOURCE_DIR}/cmake/Moonbase.cmake)
#     add_moonbase_licence(${PROJECT_NAME} PRODUCT_ID example-product FREE TRUE)
#
# PRODUCT_ID   the product's id on Moonbase's dashboard
# FREE         TRUE for a plugin that costs nothing, which its panel then says, and offers no trial
#
# The rest are SampleRealm's unless given. None is a secret:
# ENDPOINT      the account's address, as https://example.moonbase.sh
# PUBLIC_KEY    a file holding the account's public key, as the dashboard gives it
# OFFLINE_PAGE  the page that swaps a machine file for a licence file. Moonbase's own when given empty
# LOGO          an SVG for the panel, with no CSS classes or xlink, which JUCE doesn't read
# COLOURS       the panel's background, widget, thumb and accent, each as 0xff112233
#
# One given empty is empty: the panel says which of the first three is missing, and the plugin is unlicensed.

include_guard(GLOBAL)

include(${CMAKE_CURRENT_LIST_DIR}/SampleRealm.cmake)

function(add_moonbase_licence pluginTarget)
    cmake_path(GET CMAKE_CURRENT_FUNCTION_LIST_DIR PARENT_PATH modulesRepoDir)
    set(moduleDir "${modulesRepoDir}/moonbase")

    set(oneValue PRODUCT_ID FREE ENDPOINT PUBLIC_KEY OFFLINE_PAGE LOGO)
    cmake_parse_arguments(arg "" "${oneValue}" "COLOURS" ${ARGN})

    if(arg_UNPARSED_ARGUMENTS)
        message(FATAL_ERROR "moonbase: add_moonbase_licence doesn't take: ${arg_UNPARSED_ARGUMENTS}")
    endif()

    set(default_ENDPOINT "https://samplerealm.moonbase.sh")
    set(default_PUBLIC_KEY "${moduleDir}/PublicKey.pem")
    set(default_OFFLINE_PAGE "https://samplerealm.com/activate/offline")
    set(default_LOGO "${moduleDir}/Logo.svg")
    set(default_COLOURS 0xff0d0916 0xff1a1530 0xffa855f7 0xffec4899)

    # A setting that isn't named takes SampleRealm's. One named with nothing after it stays empty
    foreach(setting ENDPOINT PUBLIC_KEY OFFLINE_PAGE COLOURS)
        if(NOT setting IN_LIST ARGN)
            set(arg_${setting} "${default_${setting}}")
        endif()
    endforeach()

    if(NOT arg_LOGO)
        set(arg_LOGO "${default_LOGO}")
    endif()

    list(LENGTH arg_COLOURS colourCount)

    if(NOT colourCount EQUAL 4)
        message(FATAL_ERROR "moonbase: COLOURS is the background, widget, thumb and accent, not: ${arg_COLOURS}")
    endif()

    foreach(colour IN LISTS arg_COLOURS)
        string(LENGTH "${colour}" colourLength)

        if(NOT colour MATCHES "^0x[0-9a-fA-F]+$" OR NOT colourLength EQUAL 10)
            message(FATAL_ERROR "moonbase: a colour is as 0xff112233, alpha first, not: ${colour}")
        endif()
    endforeach()

    foreach(page ENDPOINT OFFLINE_PAGE)
        if(arg_${page} AND NOT arg_${page} MATCHES "^https://[A-Za-z0-9./_-]+$")
            message(FATAL_ERROR "moonbase: ${page} is an https address, not: ${arg_${page}}")
        endif()
    endforeach()

    if(arg_PRODUCT_ID AND NOT arg_PRODUCT_ID MATCHES "^[A-Za-z0-9_-]+$")
        message(FATAL_ERROR "moonbase: PRODUCT_ID is the product's id on Moonbase's dashboard, not: ${arg_PRODUCT_ID}")
    endif()

    if(NOT arg_ENDPOINT OR NOT arg_PRODUCT_ID OR NOT arg_PUBLIC_KEY)
        message(WARNING "moonbase: the endpoint, product or public key isn't set, so no licence will verify")
    else()
        message(STATUS "moonbase: ${arg_PRODUCT_ID} at ${arg_ENDPOINT}")
    endif()

    # Release 4.16.1, by commit so a moved tag can't change it
    CPMAddPackage(
        NAME
          moonbase-cpp
        GIT_TAG
          bb5ccc7d91d886b1bd6b5f0dc10dc6b0dcd2b306
        GITHUB_REPOSITORY
          Moonbase-sh/moonbase-cpp
        DOWNLOAD_ONLY
          YES
    )

    juce_add_module("${moonbase-cpp_SOURCE_DIR}/modules/moonbase_licensing")
    juce_add_module("${moduleDir}" ALIAS_NAMESPACE samplerealm)

    # Under the names the module reads them by, whatever the plugin's files are called
    set(assetDir "${CMAKE_CURRENT_BINARY_DIR}/moonbase-assets")
    configure_file("${arg_LOGO}" "${assetDir}/Logo.svg" COPYONLY)

    if(arg_PUBLIC_KEY)
        configure_file("${arg_PUBLIC_KEY}" "${assetDir}/PublicKey.pem" COPYONLY)
    else()
        file(CONFIGURE OUTPUT "${assetDir}/PublicKey.pem" CONTENT "\n")
    endif()

    # Moonbase's panel is drawn by JUCE, not the page, so it can't use the page's font
    juce_add_binary_data(moonbase_assets
        HEADER_NAME "MoonbaseAssets.h"
        NAMESPACE MoonbaseAssets
        SOURCES
            "${assetDir}/Logo.svg"
            "${assetDir}/PublicKey.pem"
            "${moduleDir}/OrbitronVariable.ttf")

    set_target_properties(moonbase_assets PROPERTIES POSITION_INDEPENDENT_CODE ON FOLDER "Dependencies")

    list(JOIN arg_COLOURS "," colours)

    target_link_libraries(moonbase INTERFACE moonbase_assets)
    target_compile_definitions(moonbase INTERFACE
        "SAMPLEREALM_MOONBASE_ENDPOINT=\"${arg_ENDPOINT}\""
        "SAMPLEREALM_MOONBASE_PRODUCT=\"${arg_PRODUCT_ID}\""
        "SAMPLEREALM_MOONBASE_OFFLINE_PAGE=\"${arg_OFFLINE_PAGE}\""
        "SAMPLEREALM_MOONBASE_FREE=$<BOOL:${arg_FREE}>"
        "SAMPLEREALM_MOONBASE_COLOURS=${colours}")

    target_link_libraries(${pluginTarget} PRIVATE samplerealm::moonbase)
endfunction()
