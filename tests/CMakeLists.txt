CPMAddPackage("gh:doctest/doctest@2.4.12")

add_executable(tests
    main.cpp
    CoreTests.cpp
    NetTests.cpp
    NetSocketTests.cpp
    CycloneTests.cpp
    PhysicsTests.cpp
    AdvancedPhysicsTests.cpp
    Physics2DTests.cpp
    AiTests.cpp
    EngineTests.cpp
    SceneTests.cpp
    GpuTests.cpp
)
target_link_libraries(tests PRIVATE core net cyclone cyclone2d ai engine doctest::doctest)
template_set_warnings(tests)

if(TARGET game_core)
    target_sources(tests PRIVATE InputTests.cpp MotionTests.cpp CombatTests.cpp SpecialTests.cpp MenuTests.cpp EncounterTests.cpp StageTests.cpp EnemyTests.cpp RivalTests.cpp BossTests.cpp SoundTests.cpp EndingTests.cpp TitleTests.cpp MultiplayerTests.cpp OnlineTests.cpp SettingsTests.cpp DojoTests.cpp)
    target_link_libraries(tests PRIVATE game_core)
    target_compile_definitions(tests PRIVATE LAKE_CONFIG_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../app/config"
        LAKE_ASSET_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../app/assets")
endif()

if(TARGET net_sockets)
    target_link_libraries(tests PRIVATE net_sockets)
endif()

if(TARGET gpu)
    target_link_libraries(tests PRIVATE gpu)
    template_copy_webgpu_runtime(tests)
endif()

if(TARGET net_relay)
    target_link_libraries(tests PRIVATE net_relay)
endif()

add_test(NAME tests COMMAND tests)
