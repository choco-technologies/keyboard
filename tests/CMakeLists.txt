set(DMOD_MODULE_NAME        test_libkeyboard)
set(DMOD_MODULE_VERSION     ${PROJECT_VERSION})
set(DMOD_AUTHOR_NAME        "Patryk Kubiak")
set(DMOD_STACK_SIZE         8192)
set(DMOD_PRIORITY           0)

dmod_add_test(${DMOD_MODULE_NAME} ${DMOD_MODULE_VERSION}
    libkeyboard_test.c
)

target_include_directories(${DMOD_MODULE_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../include
)

dmod_link_modules(${DMOD_MODULE_NAME}
    dmdrvi@>=2.5
    dmosi
)

target_link_libraries(${DMOD_MODULE_NAME} libkeyboard_if)

# The cfg directory of the tests (LIBKEYBOARD_CFG_DIR): the layouts the package brings (keyboards/) and the ones made for the tests
set(LIBKEYBOARD_TEST_CFG "${CMAKE_CURRENT_BINARY_DIR}/cfg")
file(GLOB _layouts CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/configs/keyboards/*.ini" "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/cfg/keyboards/*.ini")
file(COPY ${_layouts} DESTINATION "${LIBKEYBOARD_TEST_CFG}/keyboards")
# (and the one in the directory of the module, where the installer puts the files of a package: keyboards/libkeyboard/)
file(COPY "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/cfg/keyboards/libkeyboard/inmodule.ini" DESTINATION "${LIBKEYBOARD_TEST_CFG}/keyboards/libkeyboard")
target_compile_definitions(${DMOD_MODULE_NAME} PRIVATE LIBKEYBOARD_TEST_CFG="${LIBKEYBOARD_TEST_CFG}")

# Register the test module with ctest - this replays the same two steps CI
# runs (see .github/templates/ci.yml.template): install the test module's
# dependencies with dmf-get, then execute it through dmod_loader. The test's
# exit code equals its number of failed steps (see dmod_add_test).
find_program(DMF_GET_EXECUTABLE dmf-get HINTS ${DMOD_TOOLS_BIN_DIR} PATHS ENV PATH)
find_program(DMOD_LOADER_EXECUTABLE dmod_loader HINTS ${DMOD_TOOLS_BIN_DIR} PATHS ENV PATH)

if(DMF_GET_EXECUTABLE AND DMOD_LOADER_EXECUTABLE)
    add_test(
        NAME ${DMOD_MODULE_NAME}
        COMMAND ${CMAKE_COMMAND} -E env DMOD_DMF_DIR=${DMOD_DMF_DIR}
            bash -c "${DMF_GET_EXECUTABLE} install -d ${DMOD_DMF_DIR}/${DMOD_MODULE_NAME}-local.dmd -y && ${DMOD_LOADER_EXECUTABLE} ${DMOD_DMF_DIR}/${DMOD_MODULE_NAME}.dmf"
    )
else()
    message(WARNING "dmf-get/dmod_loader not found - 'ctest' will not run ${DMOD_MODULE_NAME}. Build the tools first with -DDMOD_BUILD_TOOLS=ON")
endif()
