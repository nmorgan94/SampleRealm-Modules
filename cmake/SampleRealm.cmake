# The modules a plugin links, as it links JUCE's: only the ones it lists are built into it.
#
# Usage (from the top-level CMakeLists.txt, AFTER juce_add_plugin):
#     include(${SampleRealm-Modules_SOURCE_DIR}/cmake/SampleRealm.cmake)
#     add_plugin_core(${PROJECT_NAME})
#     add_webview_ui(${PROJECT_NAME})
#     target_link_libraries(${PROJECT_NAME} PRIVATE samplerealm::webview_editor)
#
# samplerealm::controls, samplerealm::editor, samplerealm::webview_editor and samplerealm::updates are
# here. A module with settings or code of someone else's has its own file to include first:
# Licensing.cmake for samplerealm::licensing and samplerealm::activation, Moonbase.cmake for samplerealm::moonbase.

include_guard(GLOBAL)

include(${CMAKE_CURRENT_LIST_DIR}/Core.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/WebUi.cmake)

cmake_path(GET CMAKE_CURRENT_LIST_DIR PARENT_PATH modulesRepoDir)

juce_add_modules(ALIAS_NAMESPACE samplerealm
    "${modulesRepoDir}/controls"
    "${modulesRepoDir}/editor"
    "${modulesRepoDir}/webview_editor"
    "${modulesRepoDir}/updates")

# What WebViewEditor needs of JUCE. NEEDS_WEB_BROWSER and NEEDS_WEBVIEW2 stay with juce_add_plugin
target_compile_definitions(webview_editor INTERFACE JUCE_WEB_BROWSER=1 JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1)

# The names of the plugin a module is built into, for a module that keeps a file under them
function(samplerealm_module_names module)
    target_compile_definitions(${module} INTERFACE
        "SAMPLEREALM_COMPANY_NAME=\"$<TARGET_PROPERTY:JUCE_COMPANY_NAME>\""
        "SAMPLEREALM_PRODUCT_NAME=\"$<TARGET_PROPERTY:JUCE_PRODUCT_NAME>\"")
endfunction()

# The update check is kept in a file under the plugin's names
samplerealm_module_names(updates)
