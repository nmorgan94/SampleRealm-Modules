# The controls module: the parameter layout. Only add_plugin_editor calls this.

include_guard(GLOBAL)

cmake_path(GET CMAKE_CURRENT_LIST_DIR PARENT_PATH modulesRepoDir)

juce_add_module("${modulesRepoDir}/controls")

function(add_plugin_controls pluginTarget)
    target_link_libraries(${pluginTarget} PRIVATE controls)
endfunction()
