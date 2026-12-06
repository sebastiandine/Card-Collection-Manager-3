# ccm: thin executable / composition root.
# Wires concrete adapters into the services and hands them to the UI.

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

add_executable(ccm
    main.cpp
    resources/ccm.qrc
)
set_target_properties(ccm PROPERTIES OUTPUT_NAME ccm3)

if(WIN32)
    target_sources(ccm PRIVATE ccm.rc)
    set_target_properties(ccm PROPERTIES WIN32_EXECUTABLE TRUE)
endif()

target_link_libraries(ccm
    PRIVATE
        ccm_core
        ccm_ui
        Qt6::Widgets
)

if(TARGET Qt6::EntryPoint)
    target_link_libraries(ccm PRIVATE Qt6::EntryPoint)
elseif(TARGET Qt6::EntryPointImplementation)
    target_link_libraries(ccm PRIVATE Qt6::EntryPointImplementation)
endif()

if(UNIX AND NOT APPLE)
    get_filename_component(_ccm_qt_lib "${Qt6_DIR}/../../" ABSOLUTE)
    set_target_properties(ccm PROPERTIES
        BUILD_RPATH "\$ORIGIN;${_ccm_qt_lib}"
        INSTALL_RPATH "\$ORIGIN")
endif()

# Bundled preview fallbacks and the Japanese Pokémon EN name catalog.
add_custom_command(TARGET ccm POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:ccm>/assets"
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:ccm>/assets/pokemon_jp_classic"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_SOURCE_DIR}/ui/assets/ygo_card_back.png"
            "$<TARGET_FILE_DIR:ccm>/assets/ygo_card_back.png"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_SOURCE_DIR}/ui/assets/digibattle99_card_back.png"
            "$<TARGET_FILE_DIR:ccm>/assets/digibattle99_card_back.png"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_SOURCE_DIR}/ui/assets/pokemon_jp_en_catalog.json"
            "$<TARGET_FILE_DIR:ccm>/assets/pokemon_jp_en_catalog.json"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_SOURCE_DIR}/ui/assets/pokemon_jp_classic"
            "$<TARGET_FILE_DIR:ccm>/assets/pokemon_jp_classic")

if(WIN32 AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    get_filename_component(_ccm_mingw_bin "${CMAKE_CXX_COMPILER}" DIRECTORY)
    foreach(_ccm_rt_dll IN ITEMS libstdc++-6.dll libgcc_s_seh-1.dll libwinpthread-1.dll)
        if(EXISTS "${_ccm_mingw_bin}/${_ccm_rt_dll}")
            add_custom_command(TARGET ccm POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                        "${_ccm_mingw_bin}/${_ccm_rt_dll}"
                        "$<TARGET_FILE_DIR:ccm>/${_ccm_rt_dll}"
                VERBATIM)
        endif()
    endforeach()
endif()

if(WIN32)
    find_program(WINDEPLOYQT_EXECUTABLE
        NAMES windeployqt windeployqt6
        HINTS "${Qt6_DIR}/../../../bin" "${Qt6_DIR}/../../../../bin")
    if(WINDEPLOYQT_EXECUTABLE)
        message(STATUS "[ccm] windeployqt: ${WINDEPLOYQT_EXECUTABLE}")
        add_custom_command(TARGET ccm POST_BUILD
            COMMAND "${WINDEPLOYQT_EXECUTABLE}" --no-translations "$<TARGET_FILE:ccm>"
            VERBATIM)
    endif()
endif()
