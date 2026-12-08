# The modules a plugin links, as it links JUCE's: only the ones it lists are built into it.
#
# Usage (from the top-level CMakeLists.txt, AFTER juce_add_plugin):
#     include(${SampleRealm-Modules_SOURCE_DIR}/cmake/SampleRealm.cmake)
#     add_plugin_core(${PROJECT_NAME})
#     add_webview_ui(${PROJECT_NAME})
#     target_link_libraries(${PROJECT_NAME} PRIVATE samplerealm::webview_editor)
#
# samplerealm::controls, samplerealm::editor and samplerealm::webview_editor are here. A module with
# settings or code of someone else's has its own file to include first: Updates.cmake for
# samplerealm::updates, Licensing.cmake for samplerealm::licensing and samplerealm::activation.

include_guard(GLOBAL)

include(${CMAKE_CURRENT_LIST_DIR}/Core.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/WebUi.cmake)

cmake_path(GET CMAKE_CURRENT_LIST_DIR PARENT_PATH modulesRepoDir)

juce_add_modules(ALIAS_NAMESPACE samplerealm
    "${modulesRepoDir}/controls"
    "${modulesRepoDir}/editor"
    "${modulesRepoDir}/webview_editor")

# What WebViewEditor needs of JUCE. NEEDS_WEB_BROWSER and NEEDS_WEBVIEW2 stay with juce_add_plugin
target_compile_definitions(webview_editor INTERFACE JUCE_WEB_BROWSER=1 JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1)

# A page's address from the plugin's environment, empty when it isn't set. Plain http only for a site run on this machine
function(samplerealm_page_from_environment name whatItIs addressVariable)
    string(STRIP "$ENV{${name}}" address)

    if(address AND (NOT address MATCHES "^(https://|http://localhost(:[0-9]+)?/)[A-Za-z0-9./_-]+$" OR address MATCHES "/$"))
        message(FATAL_ERROR "${name} is ${whatItIs}, not: ${address}")
    endif()

    set(${addressVariable} "${address}" PARENT_SCOPE)
endfunction()

# The names of the plugin a module is built into, for a module that keeps a file under them
function(samplerealm_module_names module)
    target_compile_definitions(${module} INTERFACE
        "SAMPLEREALM_COMPANY_NAME=\"$<TARGET_PROPERTY:JUCE_COMPANY_NAME>\""
        "SAMPLEREALM_PRODUCT_NAME=\"$<TARGET_PROPERTY:JUCE_PRODUCT_NAME>\"")
endfunction()
