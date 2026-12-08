add_library(AppPhysics STATIC
    src/physics_engine.cpp
    src/physics_collision.cpp
    src/physics_rigidbody.cpp
)

target_include_directories(AppPhysics PUBLIC include)

target_link_libraries(AppPhysics
    PUBLIC glm::glm
    PUBLIC AppComponent
    PUBLIC AppEvent
    PUBLIC AppLogger
)