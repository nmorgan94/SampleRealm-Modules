# Offline licence verification and the activation bar's actions: the licensing and activation
# modules, and the Monocypher licensing verifies with. Only for a plugin that asks for a licence.
#
# Usage (from the top-level CMakeLists.txt, AFTER juce_add_plugin and SampleRealm.cmake):
#     include(${SampleRealm-Modules_SOURCE_DIR}/cmake/Licensing.cmake)
#     add_samplerealm_licence(${PROJECT_NAME} KEYS "<keyId>:<publicKey>" ACTIVATION_PAGE https://example.com/activate)
#
# KEYS             the licence signing keys the plugin trusts, each <keyId>:<publicKey> in lowercase hex, comma separated
# ACTIVATION_PAGE  the page the Activate button opens
#
# Neither is a secret. One given empty is empty, with a warning: no licence verifies, or Activate has no page to open.
#
# Links samplerealm::activation, which brings samplerealm::licensing and samplerealm::editor.
#
# add_unit_tests links licensing::fixtures into the plugin's tests, for LicenceFixtures.h, the test
# licences, and the tests of the plugin's own company name, product name and keys.

include_guard(GLOBAL)

include(${CMAKE_CURRENT_LIST_DIR}/SampleRealm.cmake)

function(add_samplerealm_licence pluginTarget)
    cmake_path(GET CMAKE_CURRENT_FUNCTION_LIST_DIR PARENT_PATH modulesRepoDir)

    cmake_parse_arguments(arg "" "KEYS;ACTIVATION_PAGE" "" ${ARGN})

    if(arg_UNPARSED_ARGUMENTS)
        message(FATAL_ERROR "licensing: add_samplerealm_licence doesn't take: ${arg_UNPARSED_ARGUMENTS}")
    endif()

    string(REGEX REPLACE "[ \t\r\n]" "" keys "${arg_KEYS}")
    string(REPLACE "," ";" keyList "${keys}")

    foreach(key IN LISTS keyList)
        if(NOT key MATCHES "^([0-9a-f]+):([0-9a-f]+)$")
            message(FATAL_ERROR "licensing: a key is <keyId>:<publicKey> in lowercase hex, not: ${key}")
        endif()

        string(LENGTH "${CMAKE_MATCH_1}" keyIdLength)
        string(LENGTH "${CMAKE_MATCH_2}" publicKeyLength)

        if(NOT keyIdLength EQUAL 16 OR NOT publicKeyLength EQUAL 64)
            message(FATAL_ERROR "licensing: a key id is 16 hex characters and a public key 64, not: ${key}")
        endif()
    endforeach()

    list(LENGTH keyList keyCount)

    if(keyCount GREATER 0)
        message(STATUS "licensing: trusting ${keyCount} key(s)")
    else()
        message(WARNING "licensing: KEYS is empty, so no licence will verify")
    endif()

    # Plain http only for a site run on this machine
    if(arg_ACTIVATION_PAGE AND (NOT arg_ACTIVATION_PAGE MATCHES "^(https://|http://localhost(:[0-9]+)?/)[A-Za-z0-9./_-]+$" OR arg_ACTIVATION_PAGE MATCHES "/$"))
        message(FATAL_ERROR "licensing: ACTIVATION_PAGE is the website's activation page, as https://example.com/activate, not: ${arg_ACTIVATION_PAGE}")
    endif()

    if(arg_ACTIVATION_PAGE)
        message(STATUS "licensing: activating at ${arg_ACTIVATION_PAGE}")
    else()
        message(WARNING "licensing: ACTIVATION_PAGE is empty, so Activate has no page to open")
    endif()

    # Release 4.0.3, by commit so a moved tag can't change it
    CPMAddPackage(
        NAME
          monocypher
        GIT_TAG
          ab2b16dd619ad5f6979a4fbe69cfa324a6fcc35f
        GITHUB_REPOSITORY
          LoupVaillant/Monocypher
        DOWNLOAD_ONLY
          YES
    )

    add_library(monocypher STATIC EXCLUDE_FROM_ALL
        "${monocypher_SOURCE_DIR}/src/monocypher.c"
        "${monocypher_SOURCE_DIR}/src/optional/monocypher-ed25519.c")

    target_include_directories(monocypher SYSTEM PUBLIC
        "${monocypher_SOURCE_DIR}/src"
        "${monocypher_SOURCE_DIR}/src/optional")

    set_target_properties(monocypher PROPERTIES
        POSITION_INDEPENDENT_CODE ON
        C_VISIBILITY_PRESET hidden
        FOLDER "Dependencies")

    juce_add_modules(ALIAS_NAMESPACE samplerealm
        "${modulesRepoDir}/licensing"
        "${modulesRepoDir}/activation")

    target_link_libraries(licensing INTERFACE monocypher)

    # The salt and the licence file take the plugin's names
    samplerealm_module_names(licensing)
    target_compile_definitions(licensing INTERFACE
        "SAMPLEREALM_ACTIVATION_URL=\"${arg_ACTIVATION_PAGE}\""
        "SAMPLEREALM_LICENCE_KEYS=\"${keys}\"")

    # LICENCE_PRODUCT_NAME comes from add_unit_tests, which knows the plugin
    add_library(licensing_fixtures INTERFACE)
    add_library(licensing::fixtures ALIAS licensing_fixtures)
    target_sources(licensing_fixtures INTERFACE "${modulesRepoDir}/Tests/plugin/LicenceBuildTests.cpp")
    target_include_directories(licensing_fixtures INTERFACE "${modulesRepoDir}/Tests")
    target_compile_definitions(licensing_fixtures INTERFACE
        LICENCE_FIXTURES_DIR="${modulesRepoDir}/Tests/fixtures/licence"
        LICENCE_KEYS="${keys}")

    target_link_libraries(${pluginTarget} PRIVATE samplerealm::activation)
endfunction()
