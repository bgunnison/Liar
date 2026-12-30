cmake_minimum_required(VERSION 3.25)
project(LiarVST3 VERSION 0.2.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT VST3_SDK_ROOT)
    set(VST3_SDK_ROOT "$ENV{VST3_SDK_ROOT}")
endif()
if(NOT EXISTS "${VST3_SDK_ROOT}/CMakeLists.txt")
    message(FATAL_ERROR "Set VST3_SDK_ROOT to the local Steinberg VST3 SDK checkout.")
endif()
file(TO_CMAKE_PATH "${VST3_SDK_ROOT}" VST3_SDK_ROOT)
list(APPEND CMAKE_MODULE_PATH "${VST3_SDK_ROOT}/cmake/modules")
include(SMTG_VST3_SDK)
include(SMTG_AddVST3Library)
set(SMTG_ENABLE_VST3_PLUGIN_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SMTG_ENABLE_VST3_HOSTING_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SMTG_ADD_VST3_UTILITIES OFF CACHE BOOL "" FORCE)
set(SMTG_ENABLE_VSTGUI_SUPPORT ON CACHE BOOL "" FORCE)
set(SMTG_RUN_VST_VALIDATOR OFF CACHE BOOL "" FORCE)
set(SMTG_CREATE_MODULE_INFO OFF CACHE BOOL "" FORCE)
set(SMTG_CREATE_PLUGIN_LINK OFF CACHE BOOL "" FORCE)
add_subdirectory("${VST3_SDK_ROOT}" "${CMAKE_BINARY_DIR}/vst3sdk")
smtg_add_vst3plugin(Liar PACKAGE_NAME "Liar" SOURCES_LIST
    src/LiarEngine.cpp src/LiarProcessor.cpp src/LiarController.cpp src/LiarPluginFactory.cpp
    "${VST3_SDK_ROOT}/public.sdk/source/main/dllmain.cpp")
target_include_directories(Liar PRIVATE "${VST3_SDK_ROOT}")
target_link_libraries(Liar PRIVATE sdk sdk_common base pluginterfaces vstgui_support)
target_compile_definitions(Liar PRIVATE $<$<CONFIG:Debug>:LIAR_DEBUG>)
set_target_properties(Liar PROPERTIES OUTPUT_NAME "Liar")
smtg_target_add_plugin_resources(Liar RESOURCES liar.uidesc logo_strip.png)
add_custom_command(TARGET Liar POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:Liar>/../Resources"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/liar.uidesc"
        "${CMAKE_CURRENT_SOURCE_DIR}/logo_strip.png" "$<TARGET_FILE_DIR:Liar>/../Resources"
    COMMAND ${CMAKE_COMMAND} "-DOUTPUT_FILE=$<TARGET_FILE_DIR:Liar>/../Resources/build_info.txt"
        "-DCONFIG=$<CONFIG>" "-DBUNDLE_BINARY=$<TARGET_FILE_NAME:Liar>"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/write_build_info.cmake" VERBATIM)
include(CTest)
if(BUILD_TESTING)
    add_executable(LiarTests tests/LiarTests.cpp src/LiarEngine.cpp src/LiarProcessor.cpp src/LiarController.cpp
        "${VST3_SDK_ROOT}/public.sdk/source/common/memorystream.cpp"
        "${VST3_SDK_ROOT}/public.sdk/source/vst/hosting/eventlist.cpp"
        "${VST3_SDK_ROOT}/public.sdk/source/vst/hosting/parameterchanges.cpp")
    target_include_directories(LiarTests PRIVATE src "${VST3_SDK_ROOT}")
    target_link_libraries(LiarTests PRIVATE sdk sdk_common base pluginterfaces vstgui_support)
    add_test(NAME LiarBehavior COMMAND LiarTests)
endif()
