qt_add_plugin(dds STATIC
        CLASS_NAME DdsPlugin
        DdsPlugin.cpp
        DdsPlugin.h
        DdsHandler.cpp
        DdsHandler.h
)
find_package(OpenImageIO CONFIG REQUIRED)
target_include_directories(dds PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(dds PRIVATE Qt6::Gui OpenImageIO::OpenImageIO)
