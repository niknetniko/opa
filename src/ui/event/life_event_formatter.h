/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#pragma once

#include <QString>
#include <optional>

struct PersonEventEntity;

struct LifeEventDescription {
    QString symbol;
    QString date;
};

std::optional<LifeEventDescription> constructBirthInformation(const std::optional<PersonEventEntity>& event);

std::optional<LifeEventDescription> constructDeathInformation(
    const std::optional<PersonEventEntity>& birthEvent,
    const std::optional<PersonEventEntity>& deathEvent
);
