#include "HardwareInfo.h"

#include <QLocale>
#include <QSettings>

#include <windows.h>
#include <dxgi.h>

// Where Windows keeps the name of the processor
static const char *const PROCESSOR_PATH = "HKEY_LOCAL_MACHINE\\HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0";
// Bytes of a gigabyte as memory is sold
static const double GIBIBYTE = 1024.0 * 1024 * 1024;

HardwareInfo::HardwareInfo(QObject *parent_ptr)
    : QObject(parent_ptr)
{
    const QSettings processor(QString::fromLatin1(PROCESSOR_PATH), QSettings::NativeFormat);
    m_processor = processor.value(QStringLiteral("ProcessorNameString")).toString().simplified();

    MEMORYSTATUSEX memory = {};
    memory.dwLength = sizeof(memory);

    if (GlobalMemoryStatusEx(&memory))
    {
        m_hardware.ram = static_cast<qint64>(memory.ullTotalPhys);
    }

    IDXGIFactory1 *factory_ptr = nullptr;

    if (FAILED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), reinterpret_cast<void **>(&factory_ptr))))
    {
        return;
    }

    IDXGIAdapter1 *adapter_ptr = nullptr;

    for (UINT i = 0; factory_ptr->EnumAdapters1(i, &adapter_ptr) == S_OK; ++i)
    {
        DXGI_ADAPTER_DESC1 description = {};
        const bool ok = SUCCEEDED(adapter_ptr->GetDesc1(&description)) && (description.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) == 0;
        const qint64 size = static_cast<qint64>(description.DedicatedVideoMemory);

        if (ok && size > m_hardware.gpu)
        {
            m_hardware.gpu = size;
            m_graphics = QString::fromWCharArray(description.Description).simplified();
        }

        adapter_ptr->Release();
    }

    factory_ptr->Release();
}

QString HardwareInfo::summary() const
{
    const QLocale locale;
    const QString ram = tr("%1 GB of memory").arg(locale.toString(m_hardware.ram / GIBIBYTE, 'f', 0));
    const QString graphics = m_graphics.isEmpty() ? tr("no graphics card")
                                                  : tr("%1 with %2 GB").arg(m_graphics, locale.toString(m_hardware.gpu / GIBIBYTE, 'f', 0));

    return m_processor + QStringLiteral(", ") + ram + QStringLiteral(", ") + graphics;
}

const Hardware &HardwareInfo::hardware() const
{
    return m_hardware;
}
