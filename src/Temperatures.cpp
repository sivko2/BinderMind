#include "Temperatures.h"

#include <windows.h>
#include <winternl.h>
#include <d3dkmthk.h>
#include <pdh.h>
#include <pdhmsg.h>

#include <vector>

// Time between two readings, in milliseconds
static const int REFRESH_MS = 2000;
// Temperatures outside of this range are errors of a sensor, in degrees Celsius
static const double LOWEST = 1;
static const double HIGHEST = 125;
// Zero degrees Celsius in kelvins
static const double KELVIN = 273.15;
// Sensors of the computer; their values are in kelvins
static const wchar_t *const ZONE_COUNTER = L"\\Thermal Zone Information(*)\\Temperature";

/*
 * Checks a temperature.
 *
 * Parameters:
 * - degrees: Degrees Celsius.
 *
 * Returns: True when it can be right.
 */
static bool isPlausible(double degrees)
{
    return degrees >= LOWEST && degrees <= HIGHEST;
}

/*
 * Asks the driver of a graphics card.
 *
 * Parameters:
 * - adapter: Graphics card.
 * - type: Question.
 * - data_ptr: Receives the answer.
 * - size: Size of the answer, in bytes.
 *
 * Returns: True when it was answered.
 */
static bool query(D3DKMT_HANDLE adapter, KMTQUERYADAPTERINFOTYPE type, void *data_ptr, UINT size)
{
    D3DKMT_QUERYADAPTERINFO info = {};
    info.hAdapter = adapter;
    info.Type = type;
    info.pPrivateDriverData = data_ptr;
    info.PrivateDriverDataSize = size;

    return NT_SUCCESS(D3DKMTQueryAdapterInfo(&info));
}

Temperatures::Temperatures(QObject *parent_ptr)
    : QObject(parent_ptr)
{
    m_timer.setInterval(REFRESH_MS);
    connect(&m_timer, &QTimer::timeout, this, &Temperatures::refresh);

    if (PdhOpenQueryW(nullptr, 0, &m_query_ptr) != ERROR_SUCCESS)
    {
        m_query_ptr = nullptr;
    }
    else if (PdhAddEnglishCounterW(m_query_ptr, ZONE_COUNTER, 0, &m_counter_ptr) != ERROR_SUCCESS)
    {
        m_counter_ptr = nullptr;
    }
}

Temperatures::~Temperatures()
{
    if (m_query_ptr != nullptr)
    {
        PdhCloseQuery(m_query_ptr);
    }
}

Temperatures::Values Temperatures::choose(const QList<Adapter> &adapters, const QList<double> &zones)
{
    double own = 0;
    double integrated = 0;
    double zone = 0;

    for (const Adapter &adapter : adapters)
    {
        if (isPlausible(adapter.degrees))
        {
            double &target = adapter.integrated ? integrated : own;
            target = qMax(target, adapter.degrees);
        }
    }

    for (const double degrees : zones)
    {
        if (isPlausible(degrees))
        {
            zone = qMax(zone, degrees);
        }
    }

    Values values;

    if (integrated > 0)
    {
        values.cpu = qRound(integrated);
    }
    else if (zone > 0)
    {
        values.cpu = qRound(zone);
        values.cpuIsZone = true;
    }

    if (own > 0)
    {
        values.gpu = qRound(own);
    }

    return values;
}

bool Temperatures::active() const
{
    return m_timer.isActive();
}

void Temperatures::setActive(bool active)
{
    if (active == m_timer.isActive())
    {
        return;
    }

    if (active)
    {
        m_timer.start();
        refresh();
    }
    else
    {
        m_timer.stop();
    }

    emit activeChanged();
}

int Temperatures::cpu() const
{
    return m_values.cpu;
}

int Temperatures::gpu() const
{
    return m_values.gpu;
}

bool Temperatures::cpuIsZone() const
{
    return m_values.cpuIsZone;
}

void Temperatures::refresh()
{
    const Values values = choose(readAdapters(), readZones());

    if (values.cpu != m_values.cpu || values.gpu != m_values.gpu || values.cpuIsZone != m_values.cpuIsZone)
    {
        m_values = values;
        emit changed();
    }
}

QList<Temperatures::Adapter> Temperatures::readAdapters()
{
    QList<Adapter> result;
    D3DKMT_ENUMADAPTERS2 list = {};

    // The first call tells the number only
    if (!NT_SUCCESS(D3DKMTEnumAdapters2(&list)) || list.NumAdapters == 0)
    {
        return result;
    }

    std::vector<D3DKMT_ADAPTERINFO> adapters(list.NumAdapters);
    list.pAdapters = adapters.data();

    if (!NT_SUCCESS(D3DKMTEnumAdapters2(&list)))
    {
        return result;
    }

    for (UINT i = 0; i < list.NumAdapters; ++i)
    {
        const D3DKMT_HANDLE handle = adapters[i].hAdapter;
        D3DKMT_ADAPTERTYPE type = {};
        D3DKMT_ADAPTER_PERFDATA data = {};

        if (query(handle, KMTQAITYPE_ADAPTERTYPE, &type, sizeof(type)) && !type.SoftwareDevice
            && query(handle, KMTQAITYPE_ADAPTERPERFDATA, &data, sizeof(data)))
        {
            // The driver counts in tenths of a degree
            result.append({ type.HybridIntegrated != 0, data.Temperature / 10.0 });
        }

        D3DKMT_CLOSEADAPTER close = {};
        close.hAdapter = handle;
        D3DKMTCloseAdapter(&close);
    }

    return result;
}

QList<double> Temperatures::readZones() const
{
    QList<double> result;

    if (m_counter_ptr == nullptr || PdhCollectQueryData(m_query_ptr) != ERROR_SUCCESS)
    {
        return result;
    }

    DWORD size = 0;
    DWORD count = 0;

    // The first call tells the size only
    if (PdhGetFormattedCounterArrayW(m_counter_ptr, PDH_FMT_DOUBLE, &size, &count, nullptr) != static_cast<PDH_STATUS>(PDH_MORE_DATA))
    {
        return result;
    }

    // Names of the sensors follow the values in the same memory
    std::vector<PDH_FMT_COUNTERVALUE_ITEM_W> items(size / sizeof(PDH_FMT_COUNTERVALUE_ITEM_W) + 1);

    if (PdhGetFormattedCounterArrayW(m_counter_ptr, PDH_FMT_DOUBLE, &size, &count, items.data()) != ERROR_SUCCESS)
    {
        return result;
    }

    for (DWORD i = 0; i < count; ++i)
    {
        if (items[i].FmtValue.CStatus == PDH_CSTATUS_VALID_DATA || items[i].FmtValue.CStatus == PDH_CSTATUS_NEW_DATA)
        {
            result.append(items[i].FmtValue.doubleValue - KELVIN);
        }
    }

    return result;
}
