// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include <QObject>

#include <memory>

// Says when the system's default output device changes (Windows: IMMNotificationClient), on the GUI thread.
// PortAudio pins the device when the stream opens, so a Bluetooth headset that connects later stayed silent
// until the app restarted (audio-engine.md section 6); AudioService reopens on this signal. Elsewhere it is quiet.
namespace cc::ui
{

class DeviceWatcher : public QObject
{
    Q_OBJECT
public:
    explicit DeviceWatcher(QObject *parent = nullptr);
    ~DeviceWatcher() override;
    Q_DISABLE_COPY_MOVE(DeviceWatcher)

signals:
    void defaultOutputChanged();

private:
    class Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace cc::ui
