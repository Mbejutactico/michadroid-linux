cmake_minimum_required(VERSION 3.16)
project(michadroid VERSION 0.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Widgets Network)

add_compile_options(-Wall -Wextra -Wpedantic)
add_compile_definitions(MICHADROID_VERSION="${PROJECT_VERSION}" QT_NO_KEYWORDS)

# Núcleo sin interfaz: lo usan la app y las pruebas
add_library(droidcore STATIC
  src/checks.cpp src/checks.h
  src/waydroid.cpp src/waydroid.h
  src/i18n.cpp src/i18n.h
)
target_include_directories(droidcore PUBLIC src)
target_link_libraries(droidcore PUBLIC Qt6::Core)
# El ayudante de administrador va dentro del programa (también en el paquete de AUR)
qt_add_resources(droidcore "ayudante" PREFIX "/" BASE data FILES data/michadroid-root.sh)

# Interfaz (también la usan las pruebas de la ventana)
add_library(droidui STATIC
  src/switch.cpp src/switch.h
  src/icons.cpp src/icons.h
  src/mainwindow.cpp src/mainwindow.h
  src/taskdialog.cpp src/taskdialog.h
)
target_link_libraries(droidui PUBLIC droidcore Qt6::Widgets Qt6::Network)
# La foto de Micha (la sorpresa del logo) va dentro del programa
qt_add_resources(droidui "micha" PREFIX "/" BASE data FILES data/micha.jpg)

add_executable(michadroid src/main.cpp)
target_link_libraries(michadroid PRIVATE droidui)
install(TARGETS michadroid RUNTIME DESTINATION bin)

option(MICHADROID_TESTS "Compilar las pruebas" ON)
if(MICHADROID_TESTS)
  enable_testing()
  find_package(Qt6 REQUIRED COMPONENTS Test)
  add_executable(test_core tests/test_core.cpp)
  target_link_libraries(test_core PRIVATE droidcore Qt6::Test)
  target_compile_definitions(test_core PRIVATE MICHADROID_SOURCE_DIR="${CMAKE_SOURCE_DIR}/src"
                                               MICHADROID_FAKE="${CMAKE_SOURCE_DIR}/tests/fake-waydroid")
  add_test(NAME core COMMAND test_core)
  set_tests_properties(core PROPERTIES TIMEOUT 120)
  add_executable(test_ui tests/test_ui.cpp)
  target_link_libraries(test_ui PRIVATE droidui Qt6::Test)
  target_compile_definitions(test_ui PRIVATE MICHADROID_FAKE="${CMAKE_SOURCE_DIR}/tests/fake-waydroid")
  add_test(NAME ui COMMAND test_ui)
  # El ayudante de administrador, en una carpeta temporal que hace de / (no toca el sistema)
  add_test(NAME ayudante COMMAND bash ${CMAKE_SOURCE_DIR}/tests/root-helper.sh)
  # TIMEOUT: si alguna ventana de diálogo quedara esperando, la prueba falla en vez de colgarse
  set_tests_properties(ui PROPERTIES TIMEOUT 120 ENVIRONMENT "QT_QPA_PLATFORM=offscreen;MICHADROID_LANG=es")
endif()
