/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include <QLabel>

/**
 * The small line under a field that says how its input was read, or why a field is disabled.
 *
 * Colours come from the KDE colour scheme: inactive text for information, neutral for warnings and negative for errors.
 */
class HintLabel : public QLabel {
    Q_OBJECT

public:
    enum class Kind { Information, Warning, Error };

    explicit HintLabel(QWidget* parent = nullptr);

    void setHint(const QString& text, Kind kind = Kind::Information);

protected:
    void changeEvent(QEvent* event) override;

private:
    Kind kind = Kind::Information;

    void updateColour();
};
