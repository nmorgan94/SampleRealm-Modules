# Offline licence verification and the activation bar's actions: the licensing and activation
# modules, and the Monocypher licensing verifies with. Only for a plugin that asks for a licence.
#
# Usage (from the top-level CMakeLists.txt, AFTER juce_add_plugin):
#     include(${SampleRealm-Modules_SOURCE_DIR}/cmake/Licensing.cmake)
#     target_link_libraries(${PROJECT_NAME} PRIVATE samplerealm::activation)
#
# samplerealm::activation brings samplerealm::licensing and samplerealm::editor. LICENCE_KEYS and
# ACTIVATION_URL are the plugin's environment variables, remembered between configures.
#
# add_unit_tests links licensing::fixtures into the plugin's tests, for LicenceFixtures.h, the test
# licences, and the tests of the plugin's own company name, product name and keys.

include_guard(GLOBAL)

include(${CMAKE_CURRENT_LIST_DIR}/SampleRealm.cmake)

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

cmake_path(GET CMAKE_CURRENT_LIST_DIR PARENT_PATH modulesRepoDir)

juce_add_modules(ALIAS_NAMESPACE samplerealm
    "${modulesRepoDir}/licensing"
    "${modulesRepoDir}/activation")

target_link_libraries(licensing INTERFACE monocypher)

samplerealm_page_from_environment(ACTIVATION_URL "the website's activation page, as https://example.com/activate" activationUrlFromEnvironment)

# Kept, as the keys are
if(activationUrlFromEnvironment)
    set(ACTIVATION_URL "${activationUrlFromEnvironment}" CACHE INTERNAL "The activation page last configured with")
endif()

string(REGEX REPLACE "[ \t\r\n]" "" keysFromEnvironment "$ENV{LICENCE_KEYS}")

# Kept so a reconfigure from a shell without the variable trusts the same keys
if(keysFromEnvironment)
    set(LICENCE_KEYS "${keysFromEnvironment}" CACHE INTERNAL "The licence keys last configured with")
    set(keySource "LICENCE_KEYS")
else()
    set(keySource "the last configure")
endif()

string(REPLACE "," ";" keyList "${LICENCE_KEYS}")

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

# For a setting with no value: a mistake when the plugin's .env gives it one, by how that starts. A .env kept for
# something else, or with the setting left empty, is none
function(licensing_setting_unset name valueStart consequence)
    set(inDotEnv "")

    if(EXISTS "${CMAKE_SOURCE_DIR}/.env")
        file(STRINGS "${CMAKE_SOURCE_DIR}/.env" inDotEnv REGEX "${name}=[\"']?${valueStart}")
    endif()

    if(inDotEnv)
        message(FATAL_ERROR "licensing: there is a .env with ${name} but it isn't set. Run `source .env`, then configure again")
    else()
        message(WARNING "licensing: ${name} isn't set, so ${consequence}")
    endif()
endfunction()

if(keyCount GREATER 0)
    message(STATUS "licensing: trusting ${keyCount} key(s) from ${keySource}")
else()
    licensing_setting_unset(LICENCE_KEYS "[0-9a-f]" "no licence will verify")
endif()

if(ACTIVATION_URL)
    message(STATUS "licensing: activating at ${ACTIVATION_URL}")
else()
    licensing_setting_unset(ACTIVATION_URL "h" "Activate has no page to open")
endif()

# The salt and the licence file take the plugin's names
samplerealm_module_names(licensing)
target_compile_definitions(licensing INTERFACE
    "SAMPLEREALM_ACTIVATION_URL=\"${ACTIVATION_URL}\""
    "SAMPLEREALM_LICENCE_KEYS=\"${LICENCE_KEYS}\"")

# LICENCE_PRODUCT_NAME comes from add_unit_tests, which knows the plugin
add_library(licensing_fixtures INTERFACE)
add_library(licensing::fixtures ALIAS licensing_fixtures)
target_sources(licensing_fixtures INTERFACE "${modulesRepoDir}/Tests/plugin/LicenceBuildTests.cpp")
target_include_directories(licensing_fixtures INTERFACE "${modulesRepoDir}/Tests")
target_compile_definitions(licensing_fixtures INTERFACE
    LICENCE_FIXTURES_DIR="${modulesRepoDir}/Tests/fixtures/licence"
    LICENCE_KEYS="${LICENCE_KEYS}")
