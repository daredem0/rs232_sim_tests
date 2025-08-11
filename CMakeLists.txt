cmake_minimum_required(VERSION 3.22)
project(UART_RS232_MOCKS C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

# Default to Debug if user didn't specify one 
if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

set(SRC_PATH c/src)
set(INC_PATH c/inc)


# Common source file
set(COMMON 
    ${SRC_PATH}/uart_socket.c 
    ${SRC_PATH}/ringbuffer.c 
    ${SRC_PATH}/uart_common.c
)

# DCE binary
add_executable(uart_mock_dce ${SRC_PATH}/uart_mock_dce.c ${COMMON})
target_include_directories(uart_mock_dce PRIVATE ${INC_PATH})

# DTE binary
add_executable(uart_mock_dte ${SRC_PATH}/uart_mock_dte.c ${COMMON})
target_include_directories(uart_mock_dte PRIVATE ${INC_PATH})

# Nice-to-have flags for better backtraces
# (GCC/Clang) -O0 + -g + keep frame pointers
foreach(t uart_mock_dce uart_mock_dte)
  target_compile_options(${t} PRIVATE
    $<$<C_COMPILER_ID:GNU,Clang>:-g -O0 -fno-omit-frame-pointer>
  )

  target_link_options(${t} PRIVATE
    $<$<C_COMPILER_ID:GNU,Clang,AppleClang>:-Wl,--build-id>
  )
endforeach()

option(ENABLE_ASAN "Enable AddressSanitizer" OFF)
if(ENABLE_ASAN)
  foreach(t uart_mock_dce uart_mock_dte)
    target_compile_options(${t} PRIVATE -fsanitize=address -fno-omit-frame-pointer)
    target_link_options(${t} PRIVATE -fsanitize=address)
  endforeach()
endif()