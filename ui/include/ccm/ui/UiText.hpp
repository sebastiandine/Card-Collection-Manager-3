#pragma once

#include "ccm/domain/Enums.hpp"

#include <QMessageBox>
#include <QString>

#include <string>
#include <string_view>

namespace ccm::ui {

[[nodiscard]] inline QString qUtf8(std::string_view text) {
    return QString::fromUtf8(text.data(), static_cast<qsizetype>(text.size()));
}

[[nodiscard]] inline std::string toUtf8(const QString& text) {
    const QByteArray bytes = text.toUtf8();
    return std::string(bytes.constData(), static_cast<std::size_t>(bytes.size()));
}

inline void showMessage(QWidget* parent, const QString& message, const QString& title,
                        QMessageBox::Icon icon = QMessageBox::Information) {
    QMessageBox box(icon, title, message, QMessageBox::Ok, parent);
    box.exec();
}

inline void showMessage(QWidget* parent, const std::string& message, const QString& title,
                        QMessageBox::Icon icon = QMessageBox::Information) {
    showMessage(parent, qUtf8(message), title, icon);
}

[[nodiscard]] inline bool confirmYesNo(QWidget* parent, const QString& message,
                                       const QString& title) {
    QMessageBox box(QMessageBox::Question, title, message,
                    QMessageBox::Yes | QMessageBox::No, parent);
    box.setDefaultButton(QMessageBox::No);
    return box.exec() == QMessageBox::Yes;
}

[[nodiscard]] inline QString deleteCardsConfirmMessage(std::size_t count,
                                                       std::string_view singleCardName) {
    if (count == 1) {
        return QStringLiteral("Delete \"%1\"?").arg(qUtf8(singleCardName));
    }
    return QStringLiteral("Delete %1 selected entries?").arg(count);
}

[[nodiscard]] inline QString displayLabelForGame(Game game) {
    switch (game) {
        case Game::Magic:           return QStringLiteral("Magic");
        case Game::Pokemon:         return QStringLiteral("Pokemon");
        case Game::YuGiOh:          return QStringLiteral("Yu-Gi-Oh!");
        case Game::DigiBattle99:    return QStringLiteral("Digimon (Digi-Battle)");
        case Game::YuGiOhBandai:    return QStringLiteral("Yu-Gi-Oh! (Bandai)");
        case Game::JapanesePokemon: return QStringLiteral("Pokemon");
    }
    return qUtf8(to_string(game));
}

}  // namespace ccm::ui
