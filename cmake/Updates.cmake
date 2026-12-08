# The updates module: asks the website for the plugin's latest version and tells the user when
# theirs is older. Needs no other module here, so a plugin without activation can have it.
#
# Usage (from the top-level CMakeLists.txt, AFTER juce_add_plugin):
#     include(${SampleRealm-Modules_SOURCE_DIR}/cmake/Updates.cmake)
#     target_link_libraries(${PROJECT_NAME} PRIVATE samplerealm::updates)
#
# UPDATE_URL is the plugin's environment variable: its page on the website, as
# https://example.com/plugins/example. Unset, the plugin never asks and shows nothing. It is remembered
# between configures, until it is taken out of the plugin's .env.

include_guard(GLOBAL)

include(${CMAKE_CURRENT_LIST_DIR}/SampleRealm.cmake)

cmake_path(GET CMAKE_CURRENT_LIST_DIR PARENT_PATH modulesRepoDir)

juce_add_module("${modulesRepoDir}/updates" ALIAS_NAMESPACE samplerealm)

samplerealm_page_from_environment(UPDATE_URL "the plugin's page on the website, as https://example.com/plugins/example" updateUrlFromEnvironment)

if(updateUrlFromEnvironment)
    # Kept so a reconfigure from a shell without the variable asks the same page
    set(UPDATE_URL "${updateUrlFromEnvironment}" CACHE INTERNAL "The plugin's page last configured with")
elseif(EXISTS "${CMAKE_SOURCE_DIR}/.env")
    file(STRINGS "${CMAKE_SOURCE_DIR}/.env" updateUrlInDotEnv REGEX "UPDATE_URL=[\"']?h")

    if(updateUrlInDotEnv AND NOT UPDATE_URL)
        message(FATAL_ERROR "updates: there is a .env with UPDATE_URL but it isn't set. Run `source .env`, then configure again")
    elseif(NOT updateUrlInDotEnv AND UPDATE_URL)
        message(STATUS "updates: UPDATE_URL is gone from .env, so ${UPDATE_URL} is forgotten")
        unset(UPDATE_URL CACHE)
    endif()
endif()

if(UPDATE_URL)
    message(STATUS "updates: asking ${UPDATE_URL}/version")
else()
    message(STATUS "updates: UPDATE_URL isn't set, so the plugin never asks")
endif()

# The check is kept in a file under the plugin's names
samplerealm_module_names(updates)
target_compile_definitions(updates INTERFACE "SAMPLEREALM_UPDATE_URL=\"${UPDATE_URL}\"")
