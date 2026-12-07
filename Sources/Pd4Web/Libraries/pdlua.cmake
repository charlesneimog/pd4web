cmake_minimum_required(VERSION 3.25)
project(pdlua)
set(LIB_DIR "${PD4WEB_EXTERNAL_DIR}/${PROJECT_NAME}")
set(LUA_DIR "${LIB_DIR}/luas/lua")

# Use the bundled Lua interpreter for WebAssembly.
pd_add_external(lua "${LIB_DIR}/pdlua.c;${LUA_DIR}/onelua.c")
add_library(pdlua ALIAS lua)
target_include_directories(lua PRIVATE "${LIB_DIR}" "${LUA_DIR}")
target_compile_definitions(lua PRIVATE MAKE_LIB LUA_USE_LINUX PD_MULTICHANNEL=1)

foreach(asset IN ITEMS pd.lua pdlua/tutorial/examples/pdx.lua InterRegular.ttf)
    get_filename_component(asset_name "${asset}" NAME)
    target_link_options(pd4web PRIVATE "--preload-file=${LIB_DIR}/${asset}@/${asset_name}")
    set_property(TARGET pd4web APPEND PROPERTY LINK_DEPENDS "${LIB_DIR}/${asset}")
endforeach()
