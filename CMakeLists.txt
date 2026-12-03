cmake_minimum_required(VERSION 3.25)
project(OSSIM C)

set(CMAKE_C_STANDARD 11)

add_compile_options(-Wall -Wextra -Wno-unused-parameter)

add_executable(ossim ossim.c queue.c scheduler.c virtmem.c)

add_executable(application application.c burst_queue.c)

enable_testing()
add_executable(test_scheduler tests/test_scheduler.c scheduler.c queue.c virtmem.c)
target_include_directories(test_scheduler PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(test_scheduler PRIVATE -UNDEBUG)
add_test(NAME scheduler_fifo_rr COMMAND test_scheduler)

# ---------------------------------------------------------------------------
# Alvo "archive": cria build/entrega.zip com todos os ficheiros necessarios
# para compilar e correr o projeto (fontes, cabecalhos, CMakeLists, scripts
# e ficheiros de cenario). E este zip que os alunos devem entregar.
#
#   cmake -S . -B build
#   cmake --build build --target archive     # -> build/entrega.zip
#
# O nome e a pasta do zip sao configuraveis:
#
#   cmake -S . -B build -DOSSIM_ARCHIVE_NAME=outro.zip -DOSSIM_ARCHIVE_DIR=/tmp
# ---------------------------------------------------------------------------

set(OSSIM_ARCHIVE_NAME "entrega.zip" CACHE STRING "Nome do ficheiro criado pelo alvo archive")
set(OSSIM_ARCHIVE_DIR "${CMAKE_BINARY_DIR}" CACHE PATH "Pasta onde o alvo archive cria o zip")

file(GLOB OSSIM_ARCHIVE_ROOT CONFIGURE_DEPENDS RELATIVE "${CMAKE_SOURCE_DIR}"
        "${CMAKE_SOURCE_DIR}/*.c"
        "${CMAKE_SOURCE_DIR}/*.h"
        "${CMAKE_SOURCE_DIR}/*.csv"
        "${CMAKE_SOURCE_DIR}/*.sh"
        "${CMAKE_SOURCE_DIR}/*.md"
        "${CMAKE_SOURCE_DIR}/*.pdf")

file(GLOB_RECURSE OSSIM_ARCHIVE_SCENARIOS CONFIGURE_DEPENDS RELATIVE "${CMAKE_SOURCE_DIR}"
        "${CMAKE_SOURCE_DIR}/scenarios/*"
        "${CMAKE_SOURCE_DIR}/tests/*"
        "${CMAKE_SOURCE_DIR}/results/*")

add_custom_target(archive
        COMMAND ${CMAKE_COMMAND} -E make_directory "${OSSIM_ARCHIVE_DIR}"
        COMMAND ${CMAKE_COMMAND} -E tar cf "${OSSIM_ARCHIVE_DIR}/${OSSIM_ARCHIVE_NAME}" --format=zip --
        CMakeLists.txt .gitignore
        ${OSSIM_ARCHIVE_ROOT}
        ${OSSIM_ARCHIVE_SCENARIOS}
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
        COMMENT "A criar ${OSSIM_ARCHIVE_DIR}/${OSSIM_ARCHIVE_NAME}"
        VERBATIM)