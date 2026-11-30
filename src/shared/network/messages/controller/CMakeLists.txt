# ObjController payload classes (MessageQueue* payloads) and the controller-id registry.
# Part of the swg_shared_network_messages link group: ObjControllerMessages.cpp calls unpackExtendedControllerData() from this library
# and this library uses put/get(NetTransform) from the messages library (static libraries may be mutually dependent in CMake).
# Wire up from src/shared/network/CMakeLists.txt:  add_subdirectory(messages/controller)  (after swg_shared_network_messages is defined)
add_library(swg_shared_network_controller_payloads STATIC ControllerPayloads.cpp)
target_include_directories(swg_shared_network_controller_payloads PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_shared_network_controller_payloads PUBLIC swg_shared_network_messages)
target_link_libraries(swg_shared_network_messages PUBLIC swg_shared_network_controller_payloads)
if(MSVC)
    target_compile_options(swg_shared_network_controller_payloads PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS)
endif()
