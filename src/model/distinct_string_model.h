/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#pragma once
#include <QStringListModel>

class QSqlQuery;

class DistinctStringModel : public QStringListModel {
    Q_OBJECT

public:
    explicit DistinctStringModel(QObject* parent = nullptr);

    /**
     * Keeps a value in the list even when no row has it yet, such as the type a new event is opened with.
     */
    void addFixedValue(const QString& value);

public Q_SLOTS:
    void reload();

protected:
    void setTable(const QString& table, const QString& field);

private:
    QString table;
    QString field;
    QStringList fixedValues;

    static QString extract(const QSqlQuery& query);
};
