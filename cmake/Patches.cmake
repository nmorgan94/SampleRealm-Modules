include_guard(GLOBAL)

# The path to give CPMAddPackage's PATCHES for a patch in cmake/patches. CPM's cache is keyed on that
# path: named by its content, so a package is fetched again only when its patch changes, not with
# each commit of this repo
function(get_package_patch name outVariable)
    set(source "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/patches/${name}.patch")
    file(SHA256 "${source}" hash)
    string(SUBSTRING "${hash}" 0 12 hash)

    set(copy "${CMAKE_BINARY_DIR}/patches/${name}-${hash}.patch")
    configure_file("${source}" "${copy}" COPYONLY)

    set(${outVariable} "${copy}" PARENT_SCOPE)
endfunction()
