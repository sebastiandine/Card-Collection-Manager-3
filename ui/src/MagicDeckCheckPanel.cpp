#include "ccm/ui/MagicDeckCheckPanel.hpp"

#include "ccm/ui/SvgIcons.hpp"
#include "ccm/ui/UiText.hpp"

#include <QFont>
#include <QLabel>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStackedWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>

#include <algorithm>

namespace ccm::ui {

MagicDeckCheckPanel::MagicDeckCheckPanel(QWidget* parent) : QWidget(parent) {
    auto* root = new QVBoxLayout(this);
    pages_ = new QStackedWidget(this);

    auto* input = new QWidget(pages_);
    auto* inputLayout = new QVBoxLayout(input);
    auto* hint = new QLabel(QStringLiteral("Paste a deck list (one card per line, quantity first)."), input);
    paste_ = new QPlainTextEdit(input);
    paste_->setPlaceholderText(QStringLiteral("4 Lightning Bolt"));
    auto* analyzeButton = new QPushButton(QStringLiteral("Analyze"), input);
    inputLayout->addWidget(hint);
    inputLayout->addWidget(paste_, 1);
    inputLayout->addWidget(analyzeButton, 0, Qt::AlignRight);

    auto* result = new QWidget(pages_);
    auto* resultLayout = new QVBoxLayout(result);
    auto* clear = new QPushButton(QStringLiteral("Clear"), result);
    results_ = new QListWidget(result);
    resultLayout->addWidget(clear, 0, Qt::AlignLeft);
    resultLayout->addWidget(results_, 1);

    pages_->addWidget(input);
    pages_->addWidget(result);
    root->addWidget(pages_);
    connect(analyzeButton, &QPushButton::clicked, this, [this]() { analyze(); });
    connect(clear, &QPushButton::clicked, this, [this]() {
        showingResult_ = false;
        pages_->setCurrentIndex(0);
    });
}

void MagicDeckCheckPanel::setCollection(std::vector<MagicCard> cards) {
    collection_ = std::move(cards);
    if (showingResult_) {
        result_ = analyzeMagicDeckCheck(parseMagicDeckList(toUtf8(paste_->toPlainText())), collection_);
        rebuild();
    }
}

void MagicDeckCheckPanel::analyze() {
    const auto deck = parseMagicDeckList(toUtf8(paste_->toPlainText()));
    if (deck.empty()) {
        showMessage(this, QStringLiteral("No numbered card lines found."), QStringLiteral("Deck Check"));
        return;
    }
    result_ = analyzeMagicDeckCheck(deck, collection_);
    showingResult_ = true;
    rebuild();
    pages_->setCurrentIndex(1);
}

void MagicDeckCheckPanel::rebuild() {
    results_->clear();
    auto addTitle = [this](const QString& title) {
        auto* item = new QListWidgetItem(title, results_);
        QFont font = item->font();
        font.setBold(true);
        item->setFont(font);
        item->setFlags(item->flags() & ~Qt::ItemIsSelectable);
    };
    addTitle(QStringLiteral("Missing"));
    if (result_.missing.empty()) {
        results_->addItem(QStringLiteral("None missing"));
    } else {
        auto missing = result_.missing;
        std::stable_sort(missing.begin(), missing.end(),
                         [](const MagicDeckMissingRow& a, const MagicDeckMissingRow& b) {
                             return (a.missingAmount == a.required) && !(b.missingAmount == b.required);
                         });
        for (const auto& row : missing) {
            const bool complete = row.missingAmount == row.required;
            auto* item = new QListWidgetItem(
                QStringLiteral("%1  %2  (need %3, missing %4)")
                    .arg(complete ? QStringLiteral("!") : QStringLiteral("~"))
                    .arg(qUtf8(row.name))
                    .arg(row.required)
                    .arg(row.missingAmount),
                results_);
            item->setIcon(QIcon(svgIconPixmap(kSvgAlert, 16, complete ? "#E53935" : "#F9A825")));
        }
    }
    addTitle(QStringLiteral("Owned"));
    if (result_.owned.empty()) {
        results_->addItem(QStringLiteral("None owned"));
    } else {
        auto owned = result_.owned;
        std::stable_sort(owned.begin(), owned.end(),
                         [](const MagicDeckOwnedRow& a, const MagicDeckOwnedRow& b) {
                             return (a.ownedAmount < a.required) && !(b.ownedAmount < b.required);
                         });
        for (const auto& row : owned) {
            const bool shortCopies = row.ownedAmount < row.required;
            auto* item = new QListWidgetItem(
                QStringLiteral("%1  %2  (need %3, owned %4)")
                    .arg(shortCopies ? QStringLiteral("~") : QStringLiteral("ok"))
                    .arg(qUtf8(row.name))
                    .arg(row.required)
                    .arg(row.ownedAmount),
                results_);
            item->setIcon(QIcon(svgIconPixmap(shortCopies ? kSvgAlert : kSvgCheck, 16,
                                              shortCopies ? "#F9A825" : "#2EA043")));
        }
    }
}

}  // namespace ccm::ui
