// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/audio/devicewatcher.h"

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <objbase.h>

#include <mmdeviceapi.h>

#include <atomic>
#endif

namespace cc::ui
{

#ifdef Q_OS_WIN

/// The COM callback. Windows calls it on a thread of its own; the signal is queued to the watcher's thread.
/// The watcher owns the object, so the IUnknown reference count is nominal (never deletes).
class DeviceWatcher::Impl : public IMMNotificationClient
{
public:
    explicit Impl(DeviceWatcher *owner)
        : m_owner(owner)
    {
        void *enumerator = nullptr;
        if (CoCreateInstance(__uuidof(MMDeviceEnumerator),
                             nullptr,
                             CLSCTX_ALL,
                             __uuidof(IMMDeviceEnumerator),
                             &enumerator)
            != S_OK) {
            return; // no COM here (a test without a GUI application): the watcher just stays quiet
        }
        m_enumerator = static_cast<IMMDeviceEnumerator *>(enumerator);
        m_enumerator->RegisterEndpointNotificationCallback(this);
    }

    virtual ~Impl() // the COM interface has none; ours sits after its slots, so the layout COM sees is intact
    {
        if (m_enumerator != nullptr) {
            m_enumerator->UnregisterEndpointNotificationCallback(this);
            m_enumerator->Release();
        }
    }

    Impl(const Impl &) = delete;
    Impl(Impl &&) = delete;
    Impl &operator=(const Impl &) = delete;
    Impl &operator=(Impl &&) = delete;

    ULONG STDMETHODCALLTYPE AddRef() override
    {
        return ++m_refs;
    }

    ULONG STDMETHODCALLTYPE Release() override
    {
        return --m_refs;
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void **object) override
    {
        if (riid == __uuidof(IUnknown) || riid == __uuidof(IMMNotificationClient)) {
            *object = static_cast<IMMNotificationClient *>(this);
            AddRef();
            return S_OK;
        }
        *object = nullptr;
        return E_NOINTERFACE;
    }

    HRESULT STDMETHODCALLTYPE OnDefaultDeviceChanged(EDataFlow flow, ERole role, LPCWSTR /*deviceId*/) override
    {
        if (flow == eRender && role == eMultimedia) { // the role PortAudio's "default output" follows
            QMetaObject::invokeMethod(m_owner, &DeviceWatcher::defaultOutputChanged, Qt::QueuedConnection);
        }
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE OnDeviceStateChanged(LPCWSTR /*deviceId*/, DWORD /*state*/) override
    {
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE OnDeviceAdded(LPCWSTR /*deviceId*/) override
    {
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE OnDeviceRemoved(LPCWSTR /*deviceId*/) override
    {
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE OnPropertyValueChanged(LPCWSTR /*deviceId*/, const PROPERTYKEY /*key*/) override
    {
        return S_OK;
    }

private:
    DeviceWatcher *m_owner;
    IMMDeviceEnumerator *m_enumerator = nullptr;
    std::atomic<ULONG> m_refs{1};
};

#else

class DeviceWatcher::Impl
{
public:
    explicit Impl(DeviceWatcher * /*owner*/)
    {
    }
};

#endif

DeviceWatcher::DeviceWatcher(QObject *parent)
    : QObject(parent)
    , m_impl(std::make_unique<Impl>(this))
{
}

DeviceWatcher::~DeviceWatcher() = default;

} // namespace cc::ui
