# A plugin's ui/: what a build of it reads, and the WebView editor's bundle.
#
# Usage (from the top-level CMakeLists.txt, AFTER juce_add_plugin, for a WebView editor):
#     include(${SampleRealm-Modules_SOURCE_DIR}/cmake/WebUi.cmake)
#     add_webview_ui(${PROJECT_NAME})

include_guard(GLOBAL)

# Gives the files a build of ui/ reads, leaving out those matching `skip`, and the file npm
# writes on every install, with the rule that installs
function(webui_sources uiDir skip inputsVariable installedVariable)
    # Visual Studio runs npm.cmd to its end only when it is named in full
    find_program(NPM_EXECUTABLE NAMES npm.cmd npm REQUIRED)

    # The commit npm installs into ui/, and here before npm has run
    cmake_path(GET CMAKE_CURRENT_FUNCTION_LIST_DIR PARENT_PATH modulesRepoDir)

    file(GLOB_RECURSE inputs CONFIGURE_DEPENDS
        "${uiDir}/src/*" "${uiDir}/public/*" "${modulesRepoDir}/web/*" "${uiDir}/package*.json" "${uiDir}/vite.config.ts"
        "${uiDir}/../Assets/*")
    list(FILTER inputs EXCLUDE REGEX "${skip}")

    set(installed "${uiDir}/node_modules/.package-lock.json")

    add_custom_command(OUTPUT "${installed}"
        COMMAND ${NPM_EXECUTABLE} ci --no-audit --no-fund
        WORKING_DIRECTORY "${uiDir}"
        DEPENDS "${uiDir}/package.json" "${uiDir}/package-lock.json"
        VERBATIM)

    set(${inputsVariable} "${inputs}" PARENT_SCOPE)
    set(${installedVariable} "${installed}" PARENT_SCOPE)
endfunction()

# Builds ui/'s plugin page into the plugin, with the WebViewEditor that shows it
function(add_webview_ui pluginTarget)
    set(uiDir "${CMAKE_CURRENT_SOURCE_DIR}/ui")
    set(webUiZip "${CMAKE_CURRENT_BINARY_DIR}/WebUI.zip")

    webui_sources("${uiDir}" "/src/demo/|/public/demo/|/web/(demo|testing)/" uiInputs npmInstalled)

    add_custom_command(OUTPUT "${webUiZip}"
        COMMAND ${NPM_EXECUTABLE} run typecheck
        COMMAND ${NPM_EXECUTABLE} run build:plugin
        COMMAND ${CMAKE_COMMAND} -E chdir "${uiDir}/dist/plugin"
                ${CMAKE_COMMAND} -E tar cf "${webUiZip}" --format=zip .
        WORKING_DIRECTORY "${uiDir}"
        DEPENDS ${uiInputs} "${npmInstalled}"
        VERBATIM)

    juce_add_binary_data(${pluginTarget}_WebUI
        HEADER_NAME "WebUIData.h"
        NAMESPACE WebUIData
        SOURCES "${webUiZip}")

    # webview_editor is built on the editor module
    include(${CMAKE_CURRENT_FUNCTION_LIST_DIR}/Editor.cmake)

    if(NOT TARGET webview_editor)
        cmake_path(GET CMAKE_CURRENT_FUNCTION_LIST_DIR PARENT_PATH modulesRepoDir)
        juce_add_module("${modulesRepoDir}/webview_editor")
    endif()

    add_plugin_editor(${pluginTarget})

    # What WebViewEditor needs of JUCE. NEEDS_WEB_BROWSER and NEEDS_WEBVIEW2 stay with juce_add_plugin
    target_compile_definitions(${pluginTarget} PRIVATE JUCE_WEB_BROWSER=1 JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1)

    target_link_libraries(${pluginTarget} PRIVATE ${pluginTarget}_WebUI webview_editor)
endfunction()
