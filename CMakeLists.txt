# Bussola - build with CMake 3.10 or newer (Ubuntu 18.04, macOS 10.13, Windows 7 era tools).
# Without CMake, use scripts/build-<os>.sh or scripts\build-windows.bat.
cmake_minimum_required(VERSION 3.10)
project(bussola C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

if(MSVC)
  add_compile_options(/W4 /D_CRT_SECURE_NO_WARNINGS)
else()
  add_compile_options(-Wall -Wextra -Wconversion -Wno-sign-conversion -pedantic)
endif()

set(CORE
  core/util/bs_err.c core/codec/crc_lrc.c core/codec/values.c core/catalog/catalog.c
  core/link/link.c core/session/session.c core/registry/json.c core/registry/dut.c
  families/modbus/common/modbus.c families/modbus/rtu/modbus_rtu.c
  families/modbus/ascii/modbus_ascii.c families/modbus/tcp/modbus_tcp.c
  discovery/ports.c discovery/identify.c)

if(WIN32)
  set(OSDIR windows)
  set(OSLIBS ws2_32 iphlpapi shell32)
elseif(APPLE)
  set(OSDIR macos)
  set(OSLIBS)
else()
  set(OSDIR linux)
  set(OSLIBS)
endif()
set(PLATFORM
  platform/${OSDIR}/serial_${OSDIR}.c platform/${OSDIR}/net_${OSDIR}.c
  platform/${OSDIR}/enum_${OSDIR}.c platform/${OSDIR}/sys_${OSDIR}.c
  platform/${OSDIR}/files_${OSDIR}.c)
if(WIN32)
  set(PLATFORM platform/windows/serial_win.c platform/windows/net_win.c platform/windows/enum_win.c
               platform/windows/sys_win.c platform/windows/files_win.c)
endif()

add_library(bussola_core STATIC ${CORE} ${PLATFORM})
if(NOT WIN32)
  target_compile_definitions(bussola_core PRIVATE _DEFAULT_SOURCE)
endif()
target_link_libraries(bussola_core ${OSLIBS})

add_executable(bussola cli/main.c cli/ui.c cli/settings.c cli/wizard.c cli/console.c)
target_link_libraries(bussola bussola_core)

enable_testing()
add_executable(test_core tests/test_core.c)
target_link_libraries(test_core bussola_core)
add_test(NAME core COMMAND test_core)
if(UNIX)
  add_executable(sim_slave tests/sim_slave.c tests/sim_lib.c)
  target_link_libraries(sim_slave bussola_core)
  add_executable(test_e2e tests/test_e2e.c tests/sim_lib.c)
  target_link_libraries(test_e2e bussola_core)
  add_test(NAME e2e COMMAND test_e2e)
endif()
