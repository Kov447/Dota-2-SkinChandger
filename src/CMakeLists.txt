# ---------------------------------------------------------------------------
# d2cm_core: every non-UI module. Linked by the app and by the unit tests.
# ---------------------------------------------------------------------------
add_library(d2cm_core STATIC
    core/AppPaths.cpp           core/AppPaths.h
    core/Logger.cpp             core/Logger.h
    core/Database.cpp           core/Database.h
    core/SettingsStore.cpp      core/SettingsStore.h
    core/I18n.cpp               core/I18n.h
    core/FileUtil.cpp           core/FileUtil.h
    core/KeyValues.cpp          core/KeyValues.h
    core/SemVer.cpp             core/SemVer.h
    game/DotaLocator.cpp        game/DotaLocator.h
    game/HeroCatalog.cpp        game/HeroCatalog.h
    vpk/Crc32.cpp               vpk/Crc32.h
    vpk/VpkArchive.cpp          vpk/VpkArchive.h
    vpk/VpkWriter.cpp           vpk/VpkWriter.h
    mods/ModTypes.cpp           mods/ModTypes.h
    mods/ModManifest.cpp        mods/ModManifest.h
    mods/ModLibrary.cpp         mods/ModLibrary.h
    mods/ModPackager.cpp        mods/ModPackager.h
    compat/CompatibilityEngine.cpp compat/CompatibilityEngine.h
    profiles/ProfileManager.cpp profiles/ProfileManager.h
    backup/BackupManager.cpp    backup/BackupManager.h
    perf/HardwareInfo.cpp       perf/HardwareInfo.h
    perf/SystemMonitor.cpp      perf/SystemMonitor.h
    perf/Optimizer.cpp          perf/Optimizer.h
    perf/Benchmark.cpp          perf/Benchmark.h
    update/UpdateManager.cpp    update/UpdateManager.h
)
target_include_directories(d2cm_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(d2cm_core PUBLIC
    Qt6::Core Qt6::Gui Qt6::Sql Qt6::Network Qt6::Concurrent)
if(WIN32)
    target_link_libraries(d2cm_core PUBLIC pdh dxgi)
endif()

# ---------------------------------------------------------------------------
# d2cm: the Qt Widgets application.
# ---------------------------------------------------------------------------
qt_add_executable(d2cm WIN32
    main.cpp
    ui/AppContext.cpp           ui/AppContext.h
    ui/MainWindow.cpp           ui/MainWindow.h
    ui/Theme.cpp                ui/Theme.h
    ui/Icons.cpp                ui/Icons.h
    ui/widgets/Card.cpp         ui/widgets/Card.h
    ui/widgets/LineChart.cpp    ui/widgets/LineChart.h
    ui/widgets/CompareSlider.cpp ui/widgets/CompareSlider.h
    ui/widgets/StatusBadge.cpp  ui/widgets/StatusBadge.h
    ui/widgets/ModCard.cpp      ui/widgets/ModCard.h
    ui/widgets/FlowLayout.cpp   ui/widgets/FlowLayout.h
    ui/widgets/Page.h
    ui/pages/DashboardPage.cpp  ui/pages/DashboardPage.h
    ui/pages/CatalogPage.cpp    ui/pages/CatalogPage.h
    ui/pages/HeroesPage.cpp     ui/pages/HeroesPage.h
    ui/pages/PreviewPage.cpp    ui/pages/PreviewPage.h
    ui/pages/PerformancePage.cpp ui/pages/PerformancePage.h
    ui/pages/BenchmarkPage.cpp  ui/pages/BenchmarkPage.h
    ui/pages/VpkPage.cpp        ui/pages/VpkPage.h
    ui/pages/CompatPage.cpp     ui/pages/CompatPage.h
    ui/pages/ProfilesPage.cpp   ui/pages/ProfilesPage.h
    ui/pages/SettingsPage.cpp   ui/pages/SettingsPage.h
    ui/pages/ModDetailsDialog.cpp ui/pages/ModDetailsDialog.h
    ../resources/resources.qrc
)
set_target_properties(d2cm PROPERTIES OUTPUT_NAME "D2CosmeticManager")
target_link_libraries(d2cm PRIVATE d2cm_core Qt6::Widgets)
if(WIN32)
    target_sources(d2cm PRIVATE ../resources/app.rc)
endif()
install(TARGETS d2cm RUNTIME DESTINATION .)
