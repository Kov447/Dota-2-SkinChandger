qt_add_executable(d2cm_tests
    main.cpp
    TestUtil.h
    tst_core.cpp
    tst_vpk.cpp
    tst_library.cpp
    tst_compat.cpp
    tst_profiles_backup.cpp
    tst_perf.cpp
    tst_update.cpp
)
target_link_libraries(d2cm_tests PRIVATE d2cm_core Qt6::Test)
target_include_directories(d2cm_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(d2cm_tests PRIVATE D2CM_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
add_test(NAME d2cm_tests COMMAND d2cm_tests)
set_tests_properties(d2cm_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
