cmake_minimum_required(VERSION 3.10)  # 4.1 doesn't exist; 3.10+ is safe and modern
project(pids-RF)

set(CMAKE_CXX_STANDARD 20)

# -----------------------------
# Common Include Paths & Libs
# -----------------------------
find_package(MAVSDK REQUIRED)

find_path(LimeSuite_INCLUDE_DIR NAMES LimeSuite.h HINTS /usr/include/lime) #LimeSuite SDR API Libraries Paths
find_path(FFTW3F_INCLUDE_DIR NAMES fftw3.h HINTS /usr/include /usr/local/include) #Fastest Fourier Transform In The West Library Paths
find_path(MAVSDK_INCLUDE_DIR NAMES mavsdk/mavsdk.h HINTS /usr/include /usr/local/include)
find_path(MAVSDK_TELEMETRY_INCLUDE_DIR NAMES mavsdk/plugins/telemetry/telemetry.h HINTS /usr/include /usr/local/include)

find_library(LimeSuite_LIBRARY NAMES LimeSuite HINTS /usr/local/lib) #LimeSuite SDR API Libs
find_library(FFTW3_LIBRARY NAMES fftw3 HINTS /usr/lib /usr/lib/aarch64-linux-gnu /usr/local/lib) #FFTW3 Libs
find_library(MAVSDK_LIBRARY NAMES mavsdk HINTS /usr/lib /usr/lib/aarch64-linux-gnu /usr/local/lib)



set(COMMON_INCLUDES
        ${CMAKE_SOURCE_DIR}/rfUtilities
        ${CMAKE_SOURCE_DIR}/Utilities
        ${LimeSuite_INCLUDE_DIR}
        ${FFTW3F_INCLUDE_DIR}
        ${MAVSDK_INCLUDE_DIR}
) #These

set(COMMON_LIBS
        ${LimeSuite_LIBRARY}
        ${FFTW3_LIBRARY}
        MAVSDK::mavsdk
        m
)

# -----------------------------
# Executable 1: rfDetect
# -----------------------------
add_executable(pids-RF_Detect
        mainrfDetect.cpp
        rfUtilities/rfUtilities.cpp
        rfUtilities/limeSDR.cpp
        Utilities/ioUtilities.cpp
        rfDetect.cpp
)

target_include_directories(pids-RF_Detect PRIVATE ${COMMON_INCLUDES})
target_link_libraries(pids-RF_Detect PRIVATE ${COMMON_LIBS})

# -----------------------------
# Executable 2: rfTrack
# -----------------------------
add_executable(pids-RF_Track
        mainrfTrack.cpp
        rfUtilities/rfUtilities.cpp
        rfUtilities/limeSDR.cpp
        Utilities/ioUtilities.cpp
        rfTrack.cpp
        cubeOrange.cpp
)

target_include_directories(pids-RF_Track PRIVATE ${COMMON_INCLUDES})
target_link_libraries(pids-RF_Track PRIVATE ${COMMON_LIBS})