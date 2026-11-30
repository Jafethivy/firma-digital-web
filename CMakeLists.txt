cmake_minimum_required(VERSION 3.16)
project(FirmaDigitalWeb LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

find_package(OpenSSL 3.0 REQUIRED)
find_package(SQLite3 REQUIRED)
find_package(Threads REQUIRED)

file(GLOB_RECURSE FUENTES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/src/*.cpp)

add_executable(firma_digital ${FUENTES})
target_include_directories(firma_digital PRIVATE include third_party)
target_compile_options(firma_digital PRIVATE -Wall -Wextra)
target_link_libraries(firma_digital PRIVATE OpenSSL::SSL OpenSSL::Crypto SQLite::SQLite3 Threads::Threads)

# El ejecutable se deja en la raíz del proyecto para que encuentre public/ y sql/
set_target_properties(firma_digital PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR})
