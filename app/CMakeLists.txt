add_executable(${PROJECT_NAME} 
    src/main.cpp
    src/app.cpp
    src/scenes/scene_game_airport.cpp
)

target_include_directories(${PROJECT_NAME} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)

target_link_libraries(${PROJECT_NAME} 
    PRIVATE Engine 
    PRIVATE AppComponent 
    PRIVATE AppResource 
    PRIVATE AppWindow 
    PRIVATE AppInput
    PRIVATE AppLogger
    PRIVATE AppPhysics
)
