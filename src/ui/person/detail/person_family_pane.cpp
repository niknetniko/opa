/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "person_family_pane.h"

#include "database/data_event_broker.h"
#include "database/event/event_types.h"
#include "database/family/family_repository.h"
#include "database/name/names.h"
#include "database/person/person_sex.h"
#include "dates/date_formatter.h"
#include "ui/family/family_create_dialog.h"
#include "ui/family/family_label.h"
#include "ui/family/family_tree_window.h"
#include "widgets/formatted_identifier_delegate.h"

#include <KColorScheme>
#include <KLocalizedString>
#include <KSeparator>
#include <QEvent>
#include <QGridLayout>
#include <QLabel>
#include <QPainter>
#include <QScrollArea>
#include <QStyle>
#include <QTimer>
#include <QToolBar>
#include <QVBoxLayout>

using namespace Qt::Literals::StringLiterals;

namespace {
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
 * A label in KDE's colour for secondary text, at the normal size. Only for what is really secondary, like IDs.
 */
QLabel* createInactiveLabel(const QString& text, QWidget* parent) {
    auto* label = new QLabel(text, parent);
    auto palette = label->palette();
    KColorScheme::adjustForeground(palette, KColorScheme::InactiveText, QPalette::WindowText, KColorScheme::Window);
    label->setPalette(palette);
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
 * The colour of the lines in a card: the text colour, faded, so it works in light and dark themes.
 */
QColor lineColor(const QPalette& palette) {
    auto color = palette.color(QPalette::WindowText);
    color.setAlphaF(0.2F);
    return color;
}

/**
 * A card: the Base background with a thin rounded border, as a list or text field has.
 */
class Card : public QFrame {
public:
    using QFrame::QFrame;

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(lineColor(palette()));
        painter.setBrush(palette().color(QPalette::Base));
        painter.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 3, 3);
    }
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
}

PersonFamilyPane::PersonFamilyPane(const IntegerPrimaryKey person, QWidget* parent) : QWidget(parent), person(person) {
    scrollArea = new QScrollArea(this);
    scrollArea->setWidgetResizable(true);
    scrollArea->setFrameShape(QFrame::NoFrame);
    scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    auto* toolbar = new QToolBar(this);
    toolbar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);

    auto* addParentAction =
        toolbar->addAction(QIcon::fromTheme(u"list-add-user"_s), i18nc("@action:button", "Add Parent…"));
    connect(addParentAction, &QAction::triggered, this, [this] {
        auto* dialog = new FamilyCreateDialog(this->person, this);
        dialog->show();
    });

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

    reload();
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
    auto* content = new QWidget(scrollArea);
    content->setBackgroundRole(QPalette::Window);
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

    QString title;
    if (family.personPosition == FamilyPosition::Child) {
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
    heading->addWidget(createBoldLabel(title, section));
    heading->addStretch();
    sectionLayout->addLayout(heading);

    auto* card = new Card(section);
    card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    sectionLayout->addWidget(card);

    // One grid for the whole card, so the years of everyone line up: the name line, then the years.
    auto* grid = new QGridLayout(card);
    grid->setColumnStretch(LastColumn, 1);
    int row = 0;
    const auto addFullRow = [grid, &row](QWidget* widget) { grid->addWidget(widget, row++, 0, 1, LastColumn + 1); };

    // The couple, one partner per row; the ⚭ marks the second one.
    for (qsizetype i = 0; i < partners.size(); ++i) {
        addPersonRow(grid, row++, *partners[i], i > 0, {}, card);
    }
    if (partners.size() == 1) {
        // A single-parent family: the children have no other known parent, or a marriage names no partner.
        auto* unknown = new QHBoxLayout;
        unknown->addWidget(createMarriageSymbol(card));
        auto* label = createInactiveLabel(
            family.children.isEmpty()
                ? i18nc("@info a partner who is not known", "partner unknown")
                : i18nc("@info the other parent of the children is not known", "other parent unknown"),
            card
        );
        auto font = label->font();
        font.setItalic(true);
        label->setFont(font);
        unknown->addWidget(label);
        unknown->addStretch();
        grid->addLayout(unknown, row++, NameColumn);
    }

    // One sentence per relationship event: a couple that married, divorced and remarried is one family.
    for (const auto& event: family.events) {
        addFullRow(new QLabel(relationshipText(event), card));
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
            const auto title =
                parentIt == family.partners.end()
                    ? i18nc("@title half-siblings of the person, in the card of their parents", "Half-siblings")
                    : i18nc(
                          "@title half-siblings of the person through one parent, %1 the parent",
                          "Half-siblings through %1",
                          displayName(*parentIt)
                      );
            addFullRow(new CardLine(card));
            auto* heading = new QLabel(title, card);
            heading->setWordWrap(true);
            addFullRow(heading);
        }
        addPersonRow(grid, row++, halfSibling.member, false, {}, card);
    }

    return section;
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
    name->addLayout(createNameLine(member, parent));
    if (!note.isEmpty()) {
        name->addWidget(createInactiveLabel(note, parent));
    }
    name->addStretch();
    grid->addLayout(name, row, NameColumn);
    grid->addWidget(new QLabel(formatLifeSpan(member.bornDate, member.diedDate), parent), row, YearsColumn);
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
    line->addWidget(createNameLabel(member, parent));
    line->addWidget(createInactiveLabel(
        i18nc("@item person ID after a name", "[%1]", format_id(FormattedIdentifierDelegate::PERSON, member.personId)),
        parent
    ));
    line->addWidget(new QLabel(Sex::toIcon(member.sex), parent));
    return line;
}

QLabel* PersonFamilyPane::createNameLabel(const PersonFamilyMemberEntity& member, QWidget* parent) {
    if (member.personId == person) {
        // The person themselves: bold, and not a link to where you already are.
        auto* label = createBoldLabel(displayName(member), parent);
        label->setTextFormat(Qt::PlainText);
        label->setToolTip(lifeDetails(member));
        return label;
    }

    const auto name = displayName(member).toHtmlEscaped();

    auto* label = new QLabel(parent);
    label->setToolTip(lifeDetails(member));
    label->setTextFormat(Qt::RichText);
    label->setText(u"<a href=\"%1\">%2</a>"_s.arg(member.personId).arg(name));
    label->setTextInteractionFlags(Qt::LinksAccessibleByMouse | Qt::LinksAccessibleByKeyboard);
    connect(label, &QLabel::linkActivated, this, [this](const QString& link) {
        Q_EMIT personActivated(link.toLongLong());
    });
    return label;
}
