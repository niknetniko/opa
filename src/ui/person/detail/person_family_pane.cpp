/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "person_family_pane.h"

#include "database/data_event_broker.h"
#include "database/database.h"
#include "database/event/event_repository.h"
#include "database/event/event_roles.h"
#include "database/event/event_types.h"
#include "database/family/family_editing.h"
#include "database/family/family_repository.h"
#include "database/name/names.h"
#include "database/person/person_sex.h"
#include "dates/date_formatter.h"
#include "ui/event/event_editor_dialog.h"
#include "ui/family/family_create_dialog.h"
#include "ui/family/family_label.h"
#include "ui/family/family_tree_window.h"
#include "ui/family/partner_add_dialog.h"
#include "ui/person/person_chooser.h"
#include "ui/person/person_create_dialog.h"
#include "ui/person/person_label.h"
#include "utils/enum_utils.h"
#include "widgets/formatted_identifier_delegate.h"

#include <KActionCollection>
#include <KColorScheme>
#include <KLocalizedString>
#include <KSeparator>
#include <KXMLGUIFactory>
#include <QApplication>
#include <QCheckBox>
#include <QContextMenuEvent>
#include <QEvent>
#include <QGridLayout>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QSet>
#include <QStyle>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QVBoxLayout>
#include <functional>

using namespace Qt::Literals::StringLiterals;

namespace {
const auto selectionListName = u"family_pane_selection"_s;

/**
 * A date and a place, as in "14 May 1880, Gent", leaving out what is missing.
 */
QString dateAndPlace(const GenealogicalDate& date, const QString& place) {
    QStringList parts;
    if (const auto text = formatDate(date); !text.isEmpty()) {
        parts.append(text);
    }
    if (!place.isEmpty()) {
        parts.append(place);
    }
    return parts.join(i18nc("@item separator between a date and a place", ", "));
}

QString lifeDetails(const PersonFamilyMemberEntity& member) {
    QStringList lines;
    if (const auto born = dateAndPlace(member.bornDate, member.bornPlace); !born.isEmpty()) {
        lines.append(i18nc("@info:tooltip %1 the date and place of birth", "Born: %1", born));
    }
    if (const auto died = dateAndPlace(member.diedDate, member.diedPlace); !died.isEmpty()) {
        lines.append(i18nc("@info:tooltip %1 the date and place of death", "Died: %1", died));
    }
    return lines.join(u'\n');
}

QString displayName(const PersonFamilyMemberEntity& member) {
    return construct_display_name(member.titles, member.givenNames, member.prefix, member.surname);
}

/**
 * An event as named in menus and messages: "Marriage [E0051]".
 */
QString eventLabel(const QString& type, const IntegerPrimaryKey eventId) {
    return i18nc(
        "@item %1 is an event type, %2 its ID",
        "%1 [%2]",
        EventTypes::toDisplayString(type),
        format_id(FormattedIdentifierDelegate::EVENT, eventId)
    );
}

/**
 * The partners of a family by name: "Jan Peeters and Anna Claeys", or one name.
 */
QString familyPeople(const FamilyKey& family) {
    const auto first = personName(family.first);
    if (!family.second) {
        return first;
    }
    return i18nc("@item two people", "%1 and %2", first, personName(*family.second));
}

/**
 * A label in KDE's colour for secondary text, at the normal size. Only for what is really secondary, like IDs.
 */
QLabel* createInactiveLabel(const QString& text, QWidget* parent) {
    auto* label = new QLabel(text, parent);
    auto palette = label->palette();
    KColorScheme::adjustForeground(palette, KColorScheme::InactiveText, QPalette::WindowText, KColorScheme::Window);
    label->setPalette(palette);
    return label;
}

QLabel* createItalicInactiveLabel(const QString& text, QWidget* parent) {
    auto* label = createInactiveLabel(text, parent);
    auto font = label->font();
    font.setItalic(true);
    label->setFont(font);
    return label;
}

QLabel* createBoldLabel(const QString& text, QWidget* parent) {
    auto* label = new QLabel(text, parent);
    auto font = label->font();
    font.setBold(true);
    label->setFont(font);
    return label;
}

/**
 * A small link, such as "Add…" after "other parent unknown".
 */
QLabel* createActionLink(const QString& text, const std::function<void()>& action, QWidget* parent) {
    auto* label = new QLabel(u"<a href=\"#\">%1</a>"_s.arg(text.toHtmlEscaped()), parent);
    label->setTextFormat(Qt::RichText);
    label->setTextInteractionFlags(Qt::LinksAccessibleByMouse | Qt::LinksAccessibleByKeyboard);
    QObject::connect(label, &QLabel::linkActivated, parent, [action] { action(); });
    return label;
}

/**
 * The colour of the lines in a card: the text colour, faded, so it works in light and dark themes.
 */
QColor lineColor(const QPalette& palette) {
    auto color = palette.color(QPalette::WindowText);
    color.setAlphaF(0.2F);
    return color;
}

/**
 * A card: the Base background with a thin rounded border, as a list or text field has.
 *
 * Some rows of its grid can be selected: a click selects them, a right click selects them and asks for their menu.
 * The selected row gets the highlight colour, as in a list.
 */
class Card : public QFrame {
public:
    using Select = std::function<void(qsizetype item)>;
    using Menu = std::function<void(qsizetype item, const QPoint& globalPosition)>;

    Card(QWidget* parent, Select select, Menu menu) : QFrame(parent), select(std::move(select)), menu(std::move(menu)) {
        setFocusPolicy(Qt::ClickFocus);
    }

    void setGrid(QGridLayout* layout) {
        grid = layout;
    }

    void addSelectableRow(const int row, const qsizetype item) {
        rows.append({row, item});
    }

    void setSelectedItem(const std::optional<qsizetype> item) {
        if (selectedItem != item) {
            selectedItem = item;
            update();
        }
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(lineColor(palette()));
        painter.setBrush(palette().color(QPalette::Base));
        painter.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 3, 3);

        for (const auto& [row, item]: rows) {
            if (item == selectedItem) {
                const auto group = hasFocus() || isAncestorOf(QApplication::focusWidget()) ? QPalette::Active
                                                                                           : QPalette::Inactive;
                auto color = palette().color(group, QPalette::Highlight);
                color.setAlphaF(0.3F);
                painter.fillRect(rowRect(row), color);
            }
        }
    }

    void mousePressEvent(QMouseEvent* event) override {
        if (const auto item = itemAt(event->position().toPoint())) {
            select(*item);
        }
        QFrame::mousePressEvent(event);
    }

    void contextMenuEvent(QContextMenuEvent* event) override {
        if (const auto item = itemAt(event->pos())) {
            select(*item);
            menu(*item, event->globalPos());
        }
    }

    void focusInEvent(QFocusEvent* event) override {
        QFrame::focusInEvent(event);
        update();
    }

    void focusOutEvent(QFocusEvent* event) override {
        QFrame::focusOutEvent(event);
        update();
    }

private:
    /**
     * A row over the whole width of the card, including half of the spacing around it.
     */
    [[nodiscard]] QRect rowRect(const int row) const {
        // Not QGridLayout::cellRect(): with word wrap the grid lays out by height for width, and then cellRect() has
        // no row heights.
        QRect cell;
        for (int column = 0; column < grid->columnCount(); ++column) {
            if (const auto* item = grid->itemAtPosition(row, column)) {
                cell = cell.united(item->geometry());
            }
        }
        const auto spacing = std::max(0, grid->verticalSpacing()) / 2;
        return {1, cell.top() - spacing, width() - 2, cell.height() + 2 * spacing};
    }

    [[nodiscard]] std::optional<qsizetype> itemAt(const QPoint& position) const {
        if (grid == nullptr) {
            return std::nullopt;
        }
        for (const auto& [row, item]: rows) {
            if (rowRect(row).contains(position)) {
                return item;
            }
        }
        return std::nullopt;
    }

    Select select;
    Menu menu;
    QGridLayout* grid = nullptr;
    QList<std::pair<int, qsizetype>> rows;
    std::optional<qsizetype> selectedItem;
};

/**
 * A thin line between the parts of a card, in the colour of its border.
 */
class CardLine : public QWidget {
public:
    using QWidget::QWidget;

    [[nodiscard]] QSize sizeHint() const override {
        return {0, 1};
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.fillRect(rect(), lineColor(palette()));
    }
};

void addSeparator(QList<QAction*>& actions, QObject* owner) {
    if (!actions.isEmpty() && !actions.last()->isSeparator()) {
        auto* separator = new QAction(owner);
        separator->setSeparator(true);
        actions.append(separator);
    }
}

/**
 * Asks to confirm a change, with a button named after it, such as "Remove".
 */
bool confirm(
    QWidget* parent,
    const QString& title,
    const QString& text,
    const QString& informativeText,
    const QString& button,
    QCheckBox* checkBox = nullptr
) {
    QMessageBox box(parent);
    box.setWindowTitle(title);
    box.setIcon(QMessageBox::Question);
    box.setText(text);
    box.setInformativeText(informativeText);
    box.setStandardButtons(QMessageBox::Ok | QMessageBox::Cancel);
    box.button(QMessageBox::Ok)->setText(button);
    box.setDefaultButton(QMessageBox::Ok);
    if (checkBox != nullptr) {
        box.setCheckBox(checkBox);
    }
    return box.exec() == QMessageBox::Ok;
}

void showSaveFailed(QWidget* parent) {
    QMessageBox::critical(
        parent,
        i18nc("@title:window", "Save Failed"),
        i18n("Could not save the change. Please try again.")
    );
}
}

bool PersonFamilyPaneItem::isSameRow(const PersonFamilyPaneItem& other) const {
    return kind == other.kind && family.key == other.family.key &&
           family.personPosition == other.family.personPosition &&
           (member ? member->personId : -1) == (other.member ? other.member->personId : -1) &&
           (event ? event->eventId : -1) == (other.event ? other.event->eventId : -1);
}

PersonFamilyPane::PersonFamilyPane(const IntegerPrimaryKey person, QWidget* parent) : QWidget(parent), person(person) {
    setComponentName(u"opa"_s, i18n("opa"));
    setXMLFile(u"person_family_pane.rc"_s);

    scrollArea = new QScrollArea(this);
    scrollArea->setWidgetResizable(true);
    scrollArea->setFrameShape(QFrame::NoFrame);
    scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scrollArea->setFocusPolicy(Qt::ClickFocus);

    auto* collection = actionCollection();
    addParentsAction = collection->addAction(u"family_pane_add_parents"_s);
    addParentsAction->setIcon(QIcon::fromTheme(u"list-add-user"_s));
    addParentsAction->setText(i18nc("@action", "Add Parents…"));
    connect(addParentsAction, &QAction::triggered, this, &PersonFamilyPane::addParents);

    addPartnerAction = collection->addAction(u"family_pane_add_partner"_s);
    addPartnerAction->setIcon(QIcon::fromTheme(u"list-add-user"_s));
    addPartnerAction->setText(i18nc("@action", "Add Partner…"));
    connect(addPartnerAction, &QAction::triggered, this, [this] { addPartner({}); });

    auto* toolbar = new QToolBar(this);
    toolbar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    toolbar->addAction(addParentsAction);
    toolbar->addAction(addPartnerAction);

    auto* pedigreeAction =
        toolbar->addAction(QIcon::fromTheme(u"distribute-graph-directed"_s), i18nc("@action:button", "Pedigree Chart"));
    connect(pedigreeAction, &QAction::triggered, this, [this] {
        auto* pedigree = new FamilyTreeWindow(this->person);
        pedigree->show();
    });

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins({});
    layout->setSpacing(0);
    // The toolbar on top, as in the tabs next to the pane.
    layout->addWidget(toolbar);
    layout->addWidget(new KSeparator(Qt::Horizontal, this));
    layout->addWidget(scrollArea);

    connectToTable<Schema::People>(this, [this] { scheduleReload(); });
    connectToTable<Schema::Names>(this, [this] { scheduleReload(); });
    connectToTable<Schema::Events>(this, [this] { scheduleReload(); });
    connectToTable<Schema::EventRelations>(this, [this] { scheduleReload(); });
    connectToTable<Schema::Locations>(this, [this] { scheduleReload(); });
    connectToTable<Schema::Citations>(this, [this] { scheduleReload(); });

    reload();
}

PersonFamilyPane::~PersonFamilyPane() {
    // The main window does not know when the pane is deleted, so the pane takes its actions out of the menus itself.
    if (auto* guiFactory = factory()) {
        guiFactory->removeClient(this);
    }
}

QList<PersonFamily> PersonFamilyPane::groupByFamily(const QList<PersonFamilyMemberEntity>& members) {
    QList<PersonFamily> families;
    for (const auto& member: members) {
        auto it = std::ranges::find_if(families, [&member](const PersonFamily& family) {
            return family.key == member.family;
        });
        if (it == families.end()) {
            PersonFamily family;
            family.key = member.family;
            family.personPosition = member.personPosition;
            families.append(family);
            it = std::prev(families.end());
        }
        (member.position == FamilyPosition::Partner ? it->partners : it->children).append(member);
    }
    return families;
}

void PersonFamilyPane::changeEvent(QEvent* event) {
    QWidget::changeEvent(event);
    // The colour of the IDs comes from the colour scheme when the labels are made, so make them again.
    if (event->type() == QEvent::PaletteChange || event->type() == QEvent::StyleChange) {
        scheduleReload();
    }
}

void PersonFamilyPane::scheduleReload() {
    if (reloadPending) {
        return;
    }
    reloadPending = true;
    QTimer::singleShot(0, this, [this] {
        reloadPending = false;
        reload();
    });
}

void PersonFamilyPane::reload() {
    const auto previousSelection = selectedItem();
    items.clear();
    selected.reset();

    auto* content = new QWidget(scrollArea);
    content->setBackgroundRole(QPalette::Window);
    content->setFocusPolicy(Qt::ClickFocus);
    cards.clear();
    auto* layout = new QVBoxLayout(content);
    // More space between families than between a heading and its card.
    layout->setSpacing(2 * style()->pixelMetric(QStyle::PM_LayoutVerticalSpacing));

    const FamilyRepository repository;
    auto families = groupByFamily(repository.findFamiliesOfPerson(person));
    for (const auto& event: repository.findRelationshipEventsOfPerson(person)) {
        const auto it = std::ranges::find_if(families, [&event](const PersonFamily& family) {
            return family.key == event.family;
        });
        if (it != families.end()) {
            it->events.append(event);
        }
    }
    for (const auto& halfSibling: repository.findHalfSiblingsOfPerson(person)) {
        const auto it = std::ranges::find_if(families, [&halfSibling](const PersonFamily& family) {
            return family.personPosition == FamilyPosition::Child && family.key == halfSibling.parentsFamily;
        });
        if (it != families.end()) {
            it->halfSiblings.append(halfSibling);
        }
    }
    if (families.isEmpty()) {
        auto* empty =
            createInactiveLabel(i18nc("@info family pane without families", "No parents or partners known."), content);
        empty->setAlignment(Qt::AlignCenter);
        empty->setWordWrap(true);
        layout->addWidget(empty);
    }
    for (const auto& family: families) {
        layout->addWidget(createFamilyCard(family, content));
    }
    layout->addStretch();

    // The old cards may still be handling the event that caused the reload.
    if (auto* old = scrollArea->takeWidget()) {
        old->deleteLater();
    }
    scrollArea->setWidget(content);

    if (previousSelection) {
        const auto it = std::ranges::find_if(items, [&](const PersonFamilyPaneItem& item) {
            return item.isSameRow(*previousSelection);
        });
        if (it != items.end()) {
            selected = std::distance(items.begin(), it);
        }
    }
    updateCards();
    updateSelectionActions();
}

void PersonFamilyPane::updateCards() const {
    for (const auto& card: cards) {
        if (card) {
            // Only cards are in the list.
            static_cast<Card*>(card.data())->setSelectedItem(selected);
        }
    }
}

std::optional<PersonFamilyPaneItem> PersonFamilyPane::selectedItem() const {
    if (!selected || *selected >= items.size()) {
        return std::nullopt;
    }
    return items.at(*selected);
}

void PersonFamilyPane::selectItem(const std::optional<PersonFamilyPaneItem> item) {
    selected.reset();
    if (item) {
        const auto it = std::ranges::find_if(items, [&](const PersonFamilyPaneItem& i) { return i.isSameRow(*item); });
        if (it != items.end()) {
            selected = std::distance(items.begin(), it);
        }
    }
    updateCards();
    updateSelectionActions();
}

QList<QAction*> PersonFamilyPane::familyActions() const {
    return currentFamilyActions;
}

QList<QAction*> PersonFamilyPane::selectionActions() const {
    return currentSelectionActions;
}

QWidget* PersonFamilyPane::createFamilyCard(const PersonFamily& family, QWidget* parent) {
    auto* section = new QWidget(parent);
    auto* sectionLayout = new QVBoxLayout(section);
    sectionLayout->setContentsMargins({});

    // The couple: the person first in their own families, otherwise the father before the mother.
    QList<const PersonFamilyMemberEntity*> partners;
    for (const auto& partner: family.partners) {
        partners.append(&partner);
    }
    if (partners.size() == 2 &&
        (partners[1]->personId == person ||
         (partners[0]->personId != person && showSecondPartnerFirst(partners[0]->sex, partners[1]->sex)))) {
        partners.swapItemsAt(0, 1);
    }
    const bool ownFamily = family.personPosition == FamilyPosition::Partner;

    QString title;
    if (!ownFamily) {
        title = i18nc("@title family of the parents in the family pane", "Parents");
    } else if (partners.size() > 1) {
        title = i18nc(
            "@title own family in the family pane, %1 the other partner",
            "Family with %1",
            displayName(*partners[1])
        );
    } else {
        title = i18nc("@title own family in the family pane without a known partner", "Family");
    }
    auto* heading = new QHBoxLayout;
    auto* titleLabel = createBoldLabel(title, section);
    titleLabel->setWordWrap(true);
    heading->addWidget(titleLabel, 1);
    heading->addWidget(createHeadingButton(family, section), 0, Qt::AlignTop);
    sectionLayout->addLayout(heading);

    auto* card = new Card(
        section,
        [this](const qsizetype item) { selectItem(items.value(item)); },
        [this](qsizetype, const QPoint& position) {
            if (currentSelectionActions.isEmpty()) {
                return;
            }
            QMenu menu(this);
            menu.addActions(currentSelectionActions);
            menu.exec(position);
        }
    );
    card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    sectionLayout->addWidget(card);
    cards.append(card);

    // One grid for the whole card, so the years of everyone line up: the name line, then the years.
    auto* grid = new QGridLayout(card);
    card->setGrid(grid);
    grid->setColumnStretch(NameColumn, 1);
    int row = 0;
    const auto addFullRow = [grid, &row](QWidget* widget) { grid->addWidget(widget, row++, 0, 1, LastColumn + 1); };
    const auto addItem = [&](PersonFamilyPaneItem::Kind kind,
                             const std::optional<PersonFamilyMemberEntity>& member,
                             const std::optional<FamilyEventEntity>& event) {
        items.append({.kind = kind, .family = family, .member = member, .event = event});
        card->addSelectableRow(row, items.size() - 1);
    };

    // The couple, one partner per row; the ⚭ marks the second one.
    for (qsizetype i = 0; i < partners.size(); ++i) {
        addItem(PersonFamilyPaneItem::Kind::Partner, *partners[i], std::nullopt);
        addPersonRow(grid, row++, *partners[i], i > 0, {}, card);
    }
    if (partners.size() == 1) {
        // A single-parent family: the children have no other known parent, or a marriage names no partner.
        auto* unknown = new QHBoxLayout;
        unknown->addWidget(createMarriageSymbol(card));
        unknown->addWidget(createItalicInactiveLabel(
            family.children.isEmpty()
                ? i18nc("@info a partner who is not known", "partner unknown")
                : i18nc("@info the other parent of the children is not known", "other parent unknown"),
            card
        ));
        if (ownFamily) {
            QList<IntegerPrimaryKey> children;
            for (const auto& child: family.children) {
                children.append(child.personId);
            }
            unknown->addWidget(createActionLink(
                i18nc("@action:button add the unknown partner", "Add…"),
                [this, children] { addPartner(children); },
                card
            ));
        }
        unknown->addStretch();
        grid->addLayout(unknown, row++, NameColumn);
    }

    // One sentence per relationship event: a couple that married, divorced and remarried is one family.
    for (const auto& event: family.events) {
        addItem(PersonFamilyPaneItem::Kind::RelationshipEvent, std::nullopt, event);
        auto* line = new QWidget(card);
        auto* lineLayout = new QHBoxLayout(line);
        lineLayout->setContentsMargins({});
        auto* sentence = new QLabel(relationshipText(event), line);
        sentence->setWordWrap(true);
        lineLayout->addWidget(sentence);
        QStringList details;
        if (event.sourceCount > 0) {
            details.append(i18ncp("@info number of sources of an event", "1 source", "%1 sources", event.sourceCount));
        }
        if (event.hasNote) {
            details.append(i18nc("@info an event has a note", "note"));
        }
        if (!details.isEmpty()) {
            lineLayout->addWidget(createInactiveLabel(
                i18nc(
                    "@info %1 the sources and note of an event",
                    "· %1",
                    details.join(i18nc("@item separator", " · "))
                ),
                line
            ));
        }
        lineLayout->addStretch();
        addFullRow(line);
    }
    if (ownFamily && partners.size() == 2 && family.events.isEmpty()) {
        auto* missing = new QHBoxLayout;
        missing->addWidget(
            createItalicInactiveLabel(i18nc("@info a couple without a marriage", "No marriage recorded"), card)
        );
        const auto key = family.key;
        missing->addWidget(createActionLink(
            i18nc("@action:button add a marriage", "Add…"),
            [this, key] { addRelationshipEvent(key, enumToString(EventTypes::Values::Marriage)); },
            card
        ));
        missing->addStretch();
        grid->addLayout(missing, row++, 0, 1, LastColumn + 1);
    }

    if (!family.children.isEmpty()) {
        addFullRow(new CardLine(card));
        const auto nameOf = [&family](const IntegerPrimaryKey partnerId) {
            const auto it = std::ranges::find(family.partners, partnerId, &PersonFamilyMemberEntity::personId);
            return it == family.partners.end() ? QString() : displayName(*it);
        };
        const auto nameOfSecond = family.key.second ? std::optional(nameOf(*family.key.second)) : std::nullopt;
        for (const auto& child: family.children) {
            // How the child is linked to the couple if not by birth, such as "adopted".
            const auto note =
                childLinkDescription(child.roleOfFirst, nameOf(family.key.first), child.roleOfSecond, nameOfSecond);
            addItem(PersonFamilyPaneItem::Kind::Child, child, std::nullopt);
            addPersonRow(grid, row++, child, false, note, card);
        }
    }

    // Half-siblings per shared parent, under a heading that names the parent.
    std::optional<IntegerPrimaryKey> sharedParent;
    for (const auto& halfSibling: family.halfSiblings) {
        if (halfSibling.sharedParentId != sharedParent) {
            sharedParent = halfSibling.sharedParentId;
            const auto parentIt =
                std::ranges::find_if(family.partners, [&halfSibling](const PersonFamilyMemberEntity& p) {
                    return p.personId == halfSibling.sharedParentId;
                });
            const auto halfSiblingsTitle =
                parentIt == family.partners.end()
                    ? i18nc("@title half-siblings of the person, in the card of their parents", "Half-siblings")
                    : i18nc(
                          "@title half-siblings of the person through one parent, %1 the parent",
                          "Half-siblings through %1",
                          displayName(*parentIt)
                      );
            addFullRow(new CardLine(card));
            auto* halfSiblingsHeading = new QLabel(halfSiblingsTitle, card);
            halfSiblingsHeading->setWordWrap(true);
            addFullRow(halfSiblingsHeading);
        }
        addItem(PersonFamilyPaneItem::Kind::HalfSibling, halfSibling.member, std::nullopt);
        addPersonRow(grid, row++, halfSibling.member, false, {}, card);
    }

    // The menu of a row is that of the card, not the copy menu of a label.
    for (auto* label: card->findChildren<QLabel*>()) {
        label->setContextMenuPolicy(Qt::NoContextMenu);
    }

    return section;
}

QWidget* PersonFamilyPane::createHeadingButton(const PersonFamily& family, QWidget* parent) {
    auto* button = new QToolButton(parent);
    button->setAutoRaise(true);
    button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    if (family.personPosition == FamilyPosition::Child) {
        button->setIcon(QIcon::fromTheme(u"document-edit"_s));
        button->setText(i18nc("@action:button change the parents", "Change…"));
        button->setToolTip(i18nc("@info:tooltip", "Change the parents"));
        connect(button, &QToolButton::clicked, this, &PersonFamilyPane::addParents);
        return button;
    }
    button->setIcon(QIcon::fromTheme(u"list-add"_s));
    button->setText(i18nc("@action:button", "Add Child"));
    button->setToolTip(i18nc("@info:tooltip", "Add a child to this family"));
    button->setPopupMode(QToolButton::InstantPopup);
    auto* menu = new QMenu(button);
    addChildMenu(menu, family.key);
    button->setMenu(menu);
    return button;
}

void PersonFamilyPane::addPersonRow(
    QGridLayout* grid,
    const int row,
    const PersonFamilyMemberEntity& member,
    const bool partner,
    const QString& note,
    QWidget* parent
) {
    auto* name = new QHBoxLayout;
    if (partner) {
        name->addWidget(createMarriageSymbol(parent));
    }
    name->addLayout(createNameLine(member, parent), 1);
    if (!note.isEmpty()) {
        name->addWidget(createInactiveLabel(note, parent));
    }
    name->addStretch();
    grid->addLayout(name, row, NameColumn);
    auto* years = new QLabel(formatLifeSpan(member.bornDate, member.diedDate), parent);
    years->setAlignment(Qt::AlignRight | Qt::AlignTop);
    grid->addWidget(years, row, YearsColumn, Qt::AlignTop);
}

QLabel* PersonFamilyPane::createMarriageSymbol(QWidget* parent) {
    auto* label = new QLabel(u"⚭"_s, parent);
    label->setToolTip(i18nc("@info:tooltip the ⚭ before a partner", "Partner"));
    // At the normal size the symbol looks like a dot.
    auto font = label->font();
    font.setPointSizeF(font.pointSizeF() * 1.5);
    label->setFont(font);
    return label;
}

QString PersonFamilyPane::relationshipText(const FamilyEventEntity& event) {
    const auto when = dateAndPlace(event.date, event.place);
    if (isValidEnum<EventTypes::Values>(event.type)) {
        switch (enumFromString<EventTypes::Values>(event.type)) {
            case EventTypes::Values::Marriage:
                return when.isEmpty() ? i18nc("@info a marriage without date or place", "Married")
                                      : i18nc("@info %1 the date and place of the marriage", "Married %1", when);
            case EventTypes::Values::Divorce:
                return when.isEmpty() ? i18nc("@info a divorce without date or place", "Divorced")
                                      : i18nc("@info %1 the date and place of the divorce", "Divorced %1", when);
            default:
                break;
        }
    }
    // Another type of relationship event: its name, then when and where.
    const auto type = EventTypes::toDisplayString(event.type);
    return when.isEmpty() ? type : i18nc("@info %1 an event type, %2 its date and place", "%1, %2", type, when);
}

QHBoxLayout* PersonFamilyPane::createNameLine(const PersonFamilyMemberEntity& member, QWidget* parent) {
    // As in the header of the person view: "Jan Peeters [P0012] ♂".
    auto* line = new QHBoxLayout;
    line->addWidget(createNameLabel(member, parent), 1);
    line->addWidget(
        createInactiveLabel(
            i18nc(
                "@item person ID after a name",
                "[%1]",
                format_id(FormattedIdentifierDelegate::PERSON, member.personId)
            ),
            parent
        ),
        0,
        Qt::AlignTop
    );
    line->addWidget(new QLabel(Sex::toIcon(member.sex), parent), 0, Qt::AlignTop);
    return line;
}

QLabel* PersonFamilyPane::createNameLabel(const PersonFamilyMemberEntity& member, QWidget* parent) {
    QLabel* label = nullptr;
    if (member.personId == person) {
        // The person themselves: bold, and not a link to where you already are.
        label = createBoldLabel(displayName(member), parent);
        label->setTextFormat(Qt::PlainText);
    } else {
        label = new QLabel(parent);
        label->setTextFormat(Qt::RichText);
        label->setText(u"<a href=\"%1\">%2</a>"_s.arg(member.personId).arg(displayName(member).toHtmlEscaped()));
        label->setTextInteractionFlags(Qt::LinksAccessibleByMouse | Qt::LinksAccessibleByKeyboard);
        connect(label, &QLabel::linkActivated, this, [this](const QString& link) {
            Q_EMIT personActivated(link.toLongLong());
        });
    }
    label->setToolTip(lifeDetails(member));
    // Long names wrap, so the years keep their column.
    label->setWordWrap(true);
    return label;
}

QAction* PersonFamilyPane::createAction(const QString& text, const QString& icon, QObject* owner) const {
    auto* action = new QAction(owner);
    action->setText(text);
    if (!icon.isEmpty()) {
        action->setIcon(QIcon::fromTheme(icon));
    }
    return action;
}

void PersonFamilyPane::updateSelectionActions() {
    if (factory() != nullptr) {
        unplugActionList(selectionListName);
    }
    currentFamilyActions.clear();
    currentSelectionActions.clear();
    // Later: an action of the old selection may be what caused this.
    if (selectionOwner) {
        selectionOwner->deleteLater();
    }
    selectionOwner = new QObject(this);
    auto* owner = selectionOwner.data();

    const auto item = selectedItem();
    if (!item) {
        plugActionLists();
        return;
    }
    const auto& family = item->family;
    const auto key = family.key;
    const bool ownFamily = family.personPosition == FamilyPosition::Partner;

    // The family of the row.
    if (ownFamily) {
        const auto other = key.second ? std::optional(key.first == person ? *key.second : key.first) : std::nullopt;
        auto* addChild = createAction(
            other ? i18nc("@action:inmenu %1 is the other partner", "Add Child to Family with %1", personName(*other))
                  : i18nc("@action:inmenu", "Add Child to Family"),
            u"list-add"_s,
            owner
        );
        auto* menu = new QMenu(this);
        connect(owner, &QObject::destroyed, menu, &QObject::deleteLater);
        addChildMenu(menu, key);
        addChild->setMenu(menu);
        currentFamilyActions.append(addChild);
    } else {
        auto* change = createAction(i18nc("@action:inmenu", "Change Parents…"), u"document-edit"_s, owner);
        connect(change, &QAction::triggered, this, &PersonFamilyPane::addParents);
        currentFamilyActions.append(change);
    }

    // The row itself.
    auto& actions = currentSelectionActions;
    if (item->member && item->member->personId != person) {
        const auto member = *item->member;
        auto* goTo =
            createAction(i18nc("@action:inmenu %1 is a person", "Go to %1", displayName(member)), u"go-jump"_s, owner);
        connect(goTo, &QAction::triggered, this, [this, member] { Q_EMIT personActivated(member.personId); });
        actions.append(goTo);
    }

    const auto addRelationshipActions = [&] {
        addSeparator(actions, owner);
        for (const auto type: EventTypes::relationshipEventsInOrder()) {
            const auto value = enumToString(type);
            auto* add = createAction(
                i18nc("@action:inmenu %1 is an event type", "Add %1…", EventTypes::toDisplayString(value)),
                u"list-add"_s,
                owner
            );
            connect(add, &QAction::triggered, this, [this, key, value] { addRelationshipEvent(key, value); });
            actions.append(add);
        }
    };

    switch (item->kind) {
        case PersonFamilyPaneItem::Kind::Partner:
            if (ownFamily && item->member->personId != person) {
                addRelationshipActions();
                if (!family.events.isEmpty()) {
                    addSeparator(actions, owner);
                    const auto member = *item->member;
                    auto* unlink = createAction(
                        i18nc("@action:inmenu %1 is a person", "Unlink %1…", displayName(member)),
                        u"remove-link"_s,
                        owner
                    );
                    connect(unlink, &QAction::triggered, this, [this, member, key] { unlinkPartner(member, key); });
                    actions.append(unlink);
                }
            }
            break;
        case PersonFamilyPaneItem::Kind::Child: {
            const auto child = *item->member;
            addSeparator(actions, owner);
            QSet<IntegerPrimaryKey> events;
            for (const auto& link: FamilyRepository().findChildLinks(child.personId, key)) {
                if (events.contains(link.eventId)) {
                    continue;
                }
                events.insert(link.eventId);
                auto* edit = createAction(
                    i18nc(
                        "@action:inmenu %1 is an event with its ID",
                        "Edit %1…",
                        eventLabel(link.eventType, link.eventId)
                    ),
                    u"document-edit"_s,
                    owner
                );
                connect(edit, &QAction::triggered, this, [this, link, child] {
                    EventEditorDialog::showDialogForExistingEvent(
                        link.eventId,
                        enumToString(EventRoles::Values::Primary),
                        link.childRelationId,
                        child.personId,
                        this
                    );
                });
                actions.append(edit);
            }
            addSeparator(actions, owner);
            auto* remove = createAction(i18nc("@action:inmenu", "Remove from This Family…"), u"list-remove"_s, owner);
            connect(remove, &QAction::triggered, this, [this, child, key] { removeChildFromFamily(child, key); });
            actions.append(remove);
            break;
        }
        case PersonFamilyPaneItem::Kind::HalfSibling:
            break;
        case PersonFamilyPaneItem::Kind::RelationshipEvent: {
            const auto event = *item->event;
            const auto label = eventLabel(event.type, event.eventId);
            auto* edit = createAction(
                i18nc("@action:inmenu %1 is an event with its ID", "Edit %1…", label),
                u"document-edit"_s,
                owner
            );
            connect(edit, &QAction::triggered, this, [this, event] { editRelationshipEvent(event, false); });
            actions.append(edit);
            auto* sources = createAction(
                i18nc("@action:inmenu %1 is the number of sources", "Sources (%1)…", event.sourceCount),
                u"view-list-text"_s,
                owner
            );
            connect(sources, &QAction::triggered, this, [this, event] { editRelationshipEvent(event, true); });
            actions.append(sources);
            addRelationshipActions();
            addSeparator(actions, owner);
            auto* remove = createAction(
                i18nc("@action:inmenu %1 is an event with its ID", "Delete %1…", label),
                u"edit-delete"_s,
                owner
            );
            connect(remove, &QAction::triggered, this, [this, event] { deleteRelationshipEvent(event); });
            actions.append(remove);
            break;
        }
    }
    if (!actions.isEmpty() && actions.last()->isSeparator()) {
        actions.removeLast();
    }

    plugActionLists();
}

void PersonFamilyPane::plugActionLists() {
    if (factory() == nullptr) {
        return;
    }
    unplugActionList(selectionListName);
    // One list: two lists at the same place in the menu do not keep their order. The context menu only has the
    // actions of the row.
    auto actions = currentFamilyActions;
    if (!actions.isEmpty() && !currentSelectionActions.isEmpty() && selectionOwner) {
        auto* separator = new QAction(selectionOwner);
        separator->setSeparator(true);
        actions.append(separator);
    }
    actions.append(currentSelectionActions);
    plugActionList(selectionListName, actions);
}

void PersonFamilyPane::addParents() {
    auto* dialog = new FamilyCreateDialog(person, this);
    dialog->show();
}

void PersonFamilyPane::addPartner(const QList<IntegerPrimaryKey>& checkedChildren) {
    auto* dialog = new PartnerAddDialog(person, checkedChildren, this);
    dialog->show();
}

void PersonFamilyPane::addChildMenu(QMenu* menu, const FamilyKey& family) {
    auto* newPerson = menu->addAction(QIcon::fromTheme(u"list-add-user"_s), i18nc("@action:inmenu", "New Person…"));
    connect(newPerson, &QAction::triggered, this, [this, family] {
        PersonCreateDialog dialog(this);
        dialog.exec();
        if (dialog.addedPersonId.isValid()) {
            addChildOnBirth(dialog.addedPersonId.toLongLong(), family);
        }
    });

    auto* existing = menu->addAction(QIcon::fromTheme(u"insert-link"_s), i18nc("@action:inmenu", "Existing Person…"));
    connect(existing, &QAction::triggered, this, [this, family] {
        if (const auto child = PersonChooser::selectPerson(this); child.isValid()) {
            addChildOnBirth(child.toLongLong(), family);
        }
    });

    auto* adopted = menu->addAction(QIcon::fromTheme(u"insert-link"_s), i18nc("@action:inmenu", "Adopted Child…"));
    connect(adopted, &QAction::triggered, this, [this, family] {
        const auto child = PersonChooser::selectPerson(this);
        if (!child.isValid()) {
            return;
        }
        QList<EventEditorDialog::OtherParticipant> parents;
        for (const auto& parent: FamilyEditing::biologicalParentsOf(family)) {
            parents.append({.personId = parent.personId, .role = enumToString(EventRoles::Values::AdoptiveParent)});
        }
        EventEditorDialog::showDialogForNewEvent(
            child.toLongLong(),
            enumToString(EventRoles::Values::Primary),
            enumToString(EventTypes::Values::Adoption),
            parents,
            this
        );
    });
}

void PersonFamilyPane::addChildOnBirth(const IntegerPrimaryKey childId, const FamilyKey& family) {
    // The parents are added in the editor, so nothing is saved until OK. Other parents on the birth stay; the editor
    // warns about two fathers or two mothers.
    const auto parents = FamilyEditing::biologicalParentsOf(family);
    if (const auto birth = EventRepository().findPrimaryBirthEventForPerson(childId)) {
        if (auto* dialog = EventEditorDialog::showDialogForExistingEvent(
                birth->id,
                birth->role,
                birth->relationId,
                childId,
                this
            )) {
            for (const auto& parent: parents) {
                dialog->addParticipant(parent.personId, parent.role);
            }
        }
        return;
    }
    QList<EventEditorDialog::OtherParticipant> others;
    for (const auto& parent: parents) {
        others.append({.personId = parent.personId, .role = parent.role});
    }
    EventEditorDialog::showDialogForNewEvent(
        childId,
        enumToString(EventRoles::Values::Primary),
        enumToString(EventTypes::Values::Birth),
        others,
        this
    );
}

void PersonFamilyPane::addRelationshipEvent(const FamilyKey& couple, const QString& type) {
    // The editor is opened for the person if they are in the couple. By convention, the partner with the lowest ID
    // is the primary.
    const auto own = couple.contains(person) ? person : couple.first;
    const auto primary = enumToString(EventRoles::Values::Primary);
    const auto partner = enumToString(EventRoles::Values::Partner);
    QList<EventEditorDialog::OtherParticipant> others;
    if (couple.second) {
        const auto other = own == couple.first ? *couple.second : couple.first;
        others.append({.personId = other, .role = own == couple.first ? partner : primary});
    }
    EventEditorDialog::showDialogForNewEvent(own, own == couple.first ? primary : partner, type, others, this);
}

void PersonFamilyPane::editRelationshipEvent(const FamilyEventEntity& event, const bool sources) {
    const auto participants = EventRepository().findRelationsForEvent(event.eventId);
    if (participants.isEmpty()) {
        return;
    }
    // Opened for the person if they take part, otherwise for the first partner.
    const auto it = std::ranges::find(participants, person, &EventParticipantEntity::personId);
    const auto& participant = it != participants.end() ? *it : participants.first();
    auto* dialog = EventEditorDialog::showDialogForExistingEvent(
        event.eventId,
        participant.role,
        participant.id,
        participant.personId,
        this
    );
    if (dialog != nullptr && sources) {
        dialog->showSourcesTab();
    }
}

void PersonFamilyPane::deleteRelationshipEvent(const FamilyEventEntity& event) {
    const auto label = eventLabel(event.type, event.eventId);
    if (!confirm(
            this,
            i18nc("@title:window", "Delete Event"),
            i18nc("@info %1 is an event with its ID", "Delete %1?", label),
            i18nc("@info", "The event is deleted for everyone in it, with its sources and note."),
            i18nc("@action:button", "Delete")
        )) {
        return;
    }
    if (!EventRepository().deleteEvent(event.eventId)) {
        qWarning() << "Could not delete event" << event.eventId;
        showSaveFailed(this);
    }
}

void PersonFamilyPane::removeChildFromFamily(const PersonFamilyMemberEntity& child, const FamilyKey& family) {
    const auto leftOver = FamilyEditing::eventsLeftWithOnlyTheChild(child.personId, family);
    const auto childName = displayName(child);

    QCheckBox* deleteBox = nullptr;
    if (!leftOver.isEmpty()) {
        const EventRepository events;
        QStringList labels;
        for (const auto eventId: leftOver) {
            if (const auto event = events.findEventById(eventId)) {
                labels.append(eventLabel(event->type, eventId));
            }
        }
        deleteBox = new QCheckBox(i18ncp(
            "@option:check %2 is a list of events, %3 a person",
            "Also delete %2; only %3 would be left in it",
            "Also delete %2; only %3 would be left in them",
            labels.size(),
            labels.join(i18nc("@item separator between events", ", ")),
            childName
        ));
    }

    if (!confirm(
            this,
            i18nc("@title:window", "Remove from Family"),
            i18nc(
                "@info %1 is a person, %2 one or two people",
                "Remove %1 from the family of %2?",
                childName,
                familyPeople(family)
            ),
            i18nc(
                "@info %1 is one or two people, %2 a person",
                "%1 will no longer be parents of %2 on any record. %2 and the events stay in the tree.",
                familyPeople(family),
                childName
            ),
            i18nc("@action:button", "Remove"),
            deleteBox
        )) {
        return;
    }
    const bool deleteLeftOver = deleteBox != nullptr && deleteBox->isChecked();

    const auto saved = executeInTransaction([&] -> std::optional<bool> {
        if (!FamilyEditing::removeChildFromFamily(child.personId, family)) {
            return std::nullopt;
        }
        if (deleteLeftOver) {
            const EventRepository events;
            for (const auto eventId: leftOver) {
                if (!events.deleteEvent(eventId)) {
                    return std::nullopt;
                }
            }
        }
        return true;
    });
    if (!saved) {
        qWarning() << "Could not remove person" << child.personId << "from family" << family.toString();
        showSaveFailed(this);
    }
}

void PersonFamilyPane::unlinkPartner(const PersonFamilyMemberEntity& partner, const FamilyKey& couple) {
    QStringList labels;
    for (const auto& event: FamilyRepository().findRelationshipEventsOfPerson(partner.personId)) {
        if (event.family == couple) {
            labels.append(eventLabel(event.type, event.eventId));
        }
    }
    const auto other = couple.first == partner.personId && couple.second ? *couple.second : couple.first;
    if (!confirm(
            this,
            i18nc("@title:window", "Unlink Partner"),
            i18nc(
                "@info %1 is a person, %2 a list of events",
                "Remove %1 from %2?",
                displayName(partner),
                labels.join(i18nc("@item separator between events", ", "))
            ),
            i18nc(
                "@info %1 is a person",
                "The events stay, with %1. If they have children together, they stay a couple through them.",
                personName(other)
            ),
            i18nc("@action:button", "Unlink")
        )) {
        return;
    }
    const auto saved = executeInTransaction([&] {
        return FamilyEditing::unlinkPartner(couple, partner.personId) ? std::optional(true) : std::nullopt;
    });
    if (!saved) {
        qWarning() << "Could not unlink person" << partner.personId << "from family" << couple.toString();
        showSaveFailed(this);
    }
}
