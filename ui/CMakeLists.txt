# ccm_ui: Qt Widgets adapter. The only target that depends on Qt.
# core stays UI-agnostic.

set(CMAKE_AUTOMOC ON)

add_library(ccm_ui STATIC
    include/ccm/ui/SwitchCtrl.hpp
    include/ccm/ui/CardListHost.hpp
    include/ccm/ui/SelectedCardHost.hpp
    include/ccm/ui/CardTableModel.hpp
    include/ccm/ui/IconColumnDelegate.hpp
    include/ccm/ui/CollectionChrome.hpp
    include/ccm/ui/ImageViewerDialog.hpp
    include/ccm/ui/VariantImagePreviewDialog.hpp
    include/ccm/ui/SettingsDialog.hpp
    include/ccm/ui/MainWindow.hpp
    include/ccm/ui/SetProgressView.hpp
    include/ccm/ui/MagicDeckCheckPanel.hpp
    include/ccm/ui/PokemonSetCompletionPanel.hpp
    include/ccm/ui/YuGiOhSetCompletionPanel.hpp
    include/ccm/ui/DigiBattle99SetCompletionPanel.hpp
    include/ccm/ui/YuGiOhBandaiSetCompletionPanel.hpp

    src/Theme.cpp
    src/SvgIcons.cpp
    src/SwitchCtrl.cpp
    src/CardTableModel.cpp
    src/IconColumnDelegate.cpp
    src/CollectionChrome.cpp
    src/ImageViewerDialog.cpp
    src/VariantImagePreviewDialog.cpp
    src/SettingsDialog.cpp
    src/MainWindow.cpp
    src/SetProgressView.cpp
    src/MagicDeckCheckPanel.cpp

    src/MagicCardListPanel.cpp
    src/MagicSelectedCardPanel.cpp
    src/MagicCardEditDialog.cpp
    src/MagicGameView.cpp

    src/PokemonCardListPanel.cpp
    src/PokemonSelectedCardPanel.cpp
    src/PokemonCardEditDialog.cpp
    src/PokemonGameView.cpp
    src/PokemonSetCompletionPanel.cpp

    src/YuGiOhCardListPanel.cpp
    src/YuGiOhSelectedCardPanel.cpp
    src/YuGiOhCardEditDialog.cpp
    src/YuGiOhGameView.cpp
    src/YuGiOhSetCompletionPanel.cpp

    src/DigiBattle99CardListPanel.cpp
    src/DigiBattle99SelectedCardPanel.cpp
    src/DigiBattle99CardEditDialog.cpp
    src/DigiBattle99GameView.cpp
    src/DigiBattle99SetCompletionPanel.cpp

    src/YuGiOhBandaiCardListPanel.cpp
    src/YuGiOhBandaiSelectedCardPanel.cpp
    src/YuGiOhBandaiCardEditDialog.cpp
    src/YuGiOhBandaiGameView.cpp
    src/YuGiOhBandaiSetCompletionPanel.cpp
)

configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/include/ccm/ui/AppVersion.hpp.in
    ${CMAKE_CURRENT_BINARY_DIR}/generated/ccm/ui/AppVersion.hpp
    @ONLY
)

target_include_directories(ccm_ui
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/generated>
)

target_link_libraries(ccm_ui
    PUBLIC
        ccm_core
        Qt6::Widgets
        Qt6::Svg
)

target_compile_features(ccm_ui PUBLIC cxx_std_20)
