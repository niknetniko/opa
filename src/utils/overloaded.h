/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#pragma once

// From https://tamir.dev/posts/that-overloaded-trick-overloading-lambdas-in-cpp17/
template<class... Ts>
struct overloaded : Ts... {
    using Ts::operator()...;
};
