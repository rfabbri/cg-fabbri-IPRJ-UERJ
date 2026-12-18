add_executable(hello hello-headless.cpp)
target_link_libraries(hello Vulkan::Vulkan)

add_executable(hello-specs hello-specs.cpp)
target_link_libraries(hello-specs Vulkan::Vulkan)
# target_link_libraries(hello0 basics)

if(UNIX AND NOT APPLE)
  foreach(target hello-triangle hello-nurbs hello-occlusion hello-occlusionv2 hello-npr hello-nprv2)
    add_executable(${target} ${target}.cpp)
    target_link_libraries(${target} Vulkan::Vulkan xcb)
  endforeach()
endif()
