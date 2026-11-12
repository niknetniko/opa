/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// ReSharper disable CppMemberFunctionMayBeStatic
// ReSharper disable CppMemberFunctionMayBeConst
#include "ui/event/event_editor_dialog.h"

#include "database/database.h"
#include "model/distinct_string_model.h"
#include "test_utils.h"

#include <KComboBox>
#include <KLocalizedString>
#include <KMessageWidget>
#include <QApplication>
#include <QSqlDatabase>
#include <QTest>

using namespace Qt::Literals::StringLiterals;

class TestEventEditorDialog : public QObject {
    Q_OBJECT

    IntegerPrimaryKey addPerson() {
        return insertQuery(u"INSERT INTO people (root, sex) VALUES (false, 'Unknown')"_s);
    }

    static KMessageWidget* parentsWarning(const EventEditorDialog& dialog) {
        return dialog.findChild<KMessageWidget*>();
    }

    /**
     * Chooses a type; the list has the types of the existing events, so an event of the type is added first.
     */
    static void setType(EventEditorDialog& dialog, const QString& type) {
        insertQuery(u"INSERT INTO events (type) VALUES ('%1')"_s.arg(type));
        auto* comboBox = dialog.findChild<KComboBox*>(u"eventTypeComboBox"_s);
        qobject_cast<DistinctStringModel*>(comboBox->model())->reload();
        comboBox->setCurrentText(type);
        QCOMPARE(comboBox->currentText(), type);
    }

    static KComboBox* typeComboBox(const EventEditorDialog& dialog) {
        return dialog.findChild<KComboBox*>(u"eventTypeComboBox"_s);
    }

private Q_SLOTS:
    void initTestCase() {
        KLocalizedString::setLanguages({u"en_US"_s});
    }

    void init() {
        QVERIFY(QSqlDatabase::isDriverAvailable(u"QSQLITE"_s));
        openDatabase(u":memory:"_s, false);
    }

    void cleanup() {
        QSqlDatabase::database().close();
    }

    void testWarnsAboutTwoFathersOnABirth() {
        EventEditorDialog dialog(addPerson(), nullptr);
        setType(dialog, u"Birth"_s);
        dialog.addParticipant(addPerson(), u"Father"_s);
        QVERIFY(!parentsWarning(dialog)->isVisibleTo(&dialog));

        dialog.addParticipant(addPerson(), u"Father"_s);

        QVERIFY(parentsWarning(dialog)->isVisibleTo(&dialog));
        QVERIFY(parentsWarning(dialog)->text().contains(u"Father"_s));
    }

    void testNoWarningOnOtherEvents() {
        EventEditorDialog dialog(addPerson(), nullptr);
        setType(dialog, u"Residence"_s);
        dialog.addParticipant(addPerson(), u"Father"_s);
        dialog.addParticipant(addPerson(), u"Father"_s);

        QVERIFY(!parentsWarning(dialog)->isVisibleTo(&dialog));
    }

    void testNewEventOfATypeWithoutEvents() {
        const auto child = addPerson();
        const auto parent = addPerson();

        EventEditorDialog::showDialogForNewEvent(
            child,
            u"Primary"_s,
            u"Adoption"_s,
            {{parent, u"AdoptiveParent"_s}},
            nullptr
        );

        EventEditorDialog* dialog = nullptr;
        for (auto* widget: QApplication::topLevelWidgets()) {
            if (auto* editor = qobject_cast<EventEditorDialog*>(widget)) {
                dialog = editor;
            }
        }
        QVERIFY(dialog != nullptr);
        QCOMPARE(typeComboBox(*dialog)->currentText(), u"Adoption"_s);
        delete dialog;
    }

    void testAddingAParticipantTwiceAddsThemOnce() {
        EventEditorDialog dialog(addPerson(), nullptr);
        setType(dialog, u"Birth"_s);
        const auto father = addPerson();
        dialog.addParticipant(father, u"Father"_s);
        dialog.addParticipant(father, u"Father"_s);

        QVERIFY(!parentsWarning(dialog)->isVisibleTo(&dialog));
    }
};

QTEST_MAIN(TestEventEditorDialog)

#include "event_editor_dialog_test.moc"
