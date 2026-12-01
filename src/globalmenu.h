// SPDX-FileCopyrightText: 2026 LingmoOS Contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "base/dbus.h"
#include "base/signal.h"

#include <cstdint>
#include <functional>
#include <memory>

namespace font {

// The viewer's com.canonical.dbusmenu export and its AppMenu.Registrar
// registration, with the compact fallback entry in the window's header kept in
// step with whether the registration has been confirmed. Mirrors the Clock's
// GlobalMenu: menu ids 2..n are actions, and the Help submenu holds About.
class GlobalMenu
{
public:
    explicit GlobalMenu(Lingmo::base::dbus::Connection* bus, std::function<void(int32_t)> activate);
    ~GlobalMenu();

    GlobalMenu(const GlobalMenu&) = delete;
    GlobalMenu& operator=(const GlobalMenu&) = delete;

    bool available() const { return m_available; }
    Lingmo::base::Signal<bool> availabilityChanged;

private:
    void registerMenu();

    Lingmo::base::dbus::Connection* m_bus;
    std::function<void(int32_t)> m_activate;
    Lingmo::base::dbus::Object m_object;
    Lingmo::base::dbus::NameWatch m_watch;
    Lingmo::base::dbus::PendingCall m_registration;
    uint64_t m_generation = 0;
    bool m_available = false;
    std::shared_ptr<bool> m_alive = std::make_shared<bool>(true);
};

} // namespace font
