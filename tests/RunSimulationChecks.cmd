@echo off
setlocal
cd /d "%~dp0.."
call "C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\Tools\VsDevCmd.bat" -arch=x64 >nul
if errorlevel 1 exit /b 1
if not exist "build\staged\checks\simulation" mkdir "build\staged\checks\simulation"
cl /nologo /EHsc /std:c++20 /MDd /I src /I "..\External_Lib\include" ^
    tests\SimulationChecks.cpp tests\SuitPhysicsChecks.cpp tests\SuitRagdollChecks.cpp tests\BodyPhysicsChecks.cpp ^
    tests\ExplorerDropChecks.cpp tests\ExplorerOrbitChecks.cpp tests\HelmOrbitChecks.cpp tests\WormholeTransitChecks.cpp tests\VehiclePhysicsChecks.cpp ^
    tests\WheelTerrainChecks.cpp tests\SharedPropChecks.cpp tests\PropArchiveChecks.cpp ^
    tests\PickupChecks.cpp tests\ModelPhysicsChecks.cpp tests\SurfaceCollisionChecks.cpp tests\CityCollisionChecks.cpp src\SuitPhysics.cpp ^
    src\Astronaut.cpp src\AstronautMesh.cpp src\CrewHair.cpp src\Multiplayer.cpp src\MarsRocks.cpp src\PropArchive.cpp ^
    src\QuantumStates.cpp src\CameraMotion.cpp src\StarSystem.cpp src\SolarSystem.cpp src\SystemFlight.cpp ^
    src\StellarActivity.cpp src\AssetManager.cpp src\UniverseCatalog.cpp src\NavigationCatalog.cpp src\MilkyWayModel.cpp ^
    src\GalacticCore.cpp src\CelestialPhenomena.cpp src\InterstellarWorlds.cpp src\KerrSpacetime.cpp src\OrbitalMechanics.cpp ^
    src\PlanetTerrain.cpp src\Atmosphere.cpp src\SaturnRings.cpp src\WormholePhysics.cpp src\KerrWormhole.cpp ^
    src\PlanetAudio.cpp src\EarthWonders.cpp src\NewYorkCity.cpp src\PlanetBirds.cpp src\PlanetMammals.cpp src\Precipitation.cpp src\glad.c ^
    /Fo"build\staged\checks\simulation\\" /Fe"build\staged\checks\simulation\SimulationChecks.exe" ^
    /link /LIBPATH:"..\External_Lib\lib" glfw3.lib opengl32.lib user32.lib gdi32.lib shell32.lib
if errorlevel 1 exit /b 1
"build\staged\checks\simulation\SimulationChecks.exe"
exit /b %errorlevel%
