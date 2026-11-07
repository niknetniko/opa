/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// ReSharper disable CppMemberFunctionMayBeStatic
#include "database/name/names.h"

#include <QTest>

using namespace Qt::Literals::StringLiterals;

class TestEnumUtils : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void knownValueIsTranslated() {
        QCOMPARE(NameOrigins::toDisplayString(u"Patronymic"_s), u"Patronymic"_s);
        QVERIFY(isValidEnum<NameOrigins::Values>(u"Patronymic"_s));
    }

    void emptyValueIsReturnedAsIs() {
        QCOMPARE(NameOrigins::toDisplayString(QString()), QString());
        QCOMPARE(NameOrigins::toDisplayString(u""_s), u""_s);
    }

    void unknownValueIsReturnedAsIs() {
        QCOMPARE(NameOrigins::toDisplayString(u"Made up by the user"_s), u"Made up by the user"_s);
    }
};

QTEST_GUILESS_MAIN(TestEnumUtils)
#include "enum_utils_test.moc"
