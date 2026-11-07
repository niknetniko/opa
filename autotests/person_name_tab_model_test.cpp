/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// ReSharper disable CppMemberFunctionMayBeStatic
// ReSharper disable CppMemberFunctionMayBeConst
#include "ui/person/detail/person_name_tab_model.h"

#include "database/database.h"
#include "database/name/name_repository.h"
#include "test_utils.h"
#include "widgets/formatted_identifier_delegate.h"

#include <QAbstractItemModelTester>
#include <QSqlDatabase>
#include <QTest>

using namespace Qt::Literals::StringLiterals;

using Model = PersonNameTabModel;

class TestPersonNameTabModel : public QObject {
    Q_OBJECT

    IntegerPrimaryKey insertPerson() {
        return insertQuery(u"INSERT INTO people (root, sex) VALUES (false, 'Unknown')"_s);
    }

    IntegerPrimaryKey insertName(IntegerPrimaryKey personId, int sort, const QString& origin) {
        const NameRepository repo;
        const auto id = repo.insertName(personId, sort);
        VERIFY_OR_THROW(id.has_value());
        VERIFY_OR_THROW(repo.updateName(*id, u""_s, u"Jan"_s, u""_s, u"Peeters"_s, u""_s, origin));
        return *id;
    }

private Q_SLOTS:
    void init() {
        QVERIFY(QSqlDatabase::isDriverAvailable(u"QSQLITE"_s));
        openDatabase(u":memory:"_s, false);
    }

    void cleanup() {
        QSqlDatabase::database().close();
    }

    void passesModelTester() {
        const auto personId = insertPerson();
        insertName(personId, 1, u"Inherited"_s);
        insertName(personId, 2, QString());

        Model model(personId);
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
    }

    void columns() {
        const auto personId = insertPerson();
        const auto nameId = insertName(personId, 1, u"Inherited"_s);

        const Model model(personId);
        QCOMPARE(model.index(0, Model::ID).data().toString(), format_id(FormattedIdentifierDelegate::NAME, nameId));
        QCOMPARE(model.index(0, Model::ID).data(SortRole).toLongLong(), nameId);
        QCOMPARE(model.index(0, Model::GIVEN_NAMES).data().toString(), u"Jan"_s);
        QCOMPARE(model.index(0, Model::SURNAME).data().toString(), u"Peeters"_s);
    }

    void firstNameIsMarkedPrimary() {
        const auto personId = insertPerson();
        insertName(personId, 1, u"Inherited"_s);
        insertName(personId, 2, u"Taken"_s);

        const Model model(personId);
        QVERIFY(model.index(0, Model::ORIGIN).data().toString().contains(u"primary"_s));
        QCOMPARE(model.index(1, Model::ORIGIN).data().toString(), u"Taken"_s);
    }

    void emptyOrUnknownOriginDoesNotCrash() {
        const auto personId = insertPerson();
        insertName(personId, 1, QString());
        insertName(personId, 2, QString());
        insertName(personId, 3, u"Typed by the user"_s);

        const Model model(personId);
        QCOMPARE(model.index(0, Model::ORIGIN).data().toString(), u"primary"_s);
        QCOMPARE(model.index(1, Model::ORIGIN).data().toString(), QString());
        QCOMPARE(model.index(2, Model::ORIGIN).data().toString(), u"Typed by the user"_s);
    }

    void primaryIsFirstNameInOrderWhateverItsNumber() {
        const auto personId = insertPerson();
        insertName(personId, 3, u"Inherited"_s);
        insertName(personId, 5, u"Taken"_s);

        const Model model(personId);
        QVERIFY(model.index(0, Model::ORIGIN).data().toString().contains(u"primary"_s));
        QCOMPARE(model.index(1, Model::ORIGIN).data().toString(), u"Taken"_s);
    }
};

QTEST_MAIN(TestPersonNameTabModel)
#include "person_name_tab_model_test.moc"
