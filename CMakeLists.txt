# Bussola - build with CMake 3.10 or newer (Ubuntu 18.04, macOS 10.13, Windows 7 era tools).
# Without CMake, use macos/build.sh, linux/build.sh or windows\build.bat.
# Shared code is in common/, system code in <system>/src.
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
  common/core/util/bs_err.c common/core/codec/crc_lrc.c common/core/codec/values.c common/core/catalog/catalog.c
  common/core/link/link.c common/core/session/session.c common/core/registry/json.c common/core/registry/dut.c
  common/families/modbus/common/modbus.c common/families/modbus/rtu/modbus_rtu.c
  common/families/modbus/ascii/modbus_ascii.c common/families/modbus/tcp/modbus_tcp.c
  common/discovery/ports.c common/discovery/identify.c)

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
  ${OSDIR}/src/serial_${OSDIR}.c ${OSDIR}/src/net_${OSDIR}.c
  ${OSDIR}/src/enum_${OSDIR}.c ${OSDIR}/src/sys_${OSDIR}.c
  ${OSDIR}/src/files_${OSDIR}.c)
if(WIN32)
  set(PLATFORM windows/src/serial_win.c windows/src/net_win.c windows/src/enum_win.c
               windows/src/sys_win.c windows/src/files_win.c)
endif()

add_library(bussola_core STATIC ${CORE} ${PLATFORM})
if(NOT WIN32)
  target_compile_definitions(bussola_core PRIVATE _DEFAULT_SOURCE)
endif()
target_link_libraries(bussola_core ${OSLIBS})

add_executable(bussola common/cli/main.c common/cli/ui.c common/cli/settings.c common/cli/wizard.c common/cli/console.c)
target_link_libraries(bussola bussola_core)

enable_testing()
add_executable(test_core common/tests/test_core.c)
target_link_libraries(test_core bussola_core)
add_test(NAME core COMMAND test_core)
if(UNIX)
  add_executable(sim_slave common/tests/sim_slave.c common/tests/sim_lib.c)
  target_link_libraries(sim_slave bussola_core)
  add_executable(test_e2e common/tests/test_e2e.c common/tests/sim_lib.c)
  target_link_libraries(test_e2e bussola_core)
  add_test(NAME e2e COMMAND test_e2e)
endif()
