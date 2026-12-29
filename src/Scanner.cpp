#include "Scanner.h"

#include <QDir>

#include <windows.h>
#include <objbase.h>
#include <oleauto.h>
#include <wia.h>

QStringList Scanner::scan(QWindow *parent_ptr, const QString &folder, const QString &name, QString &error)
{
    error.clear();
    QStringList result;
    IWiaDevMgr2 *manager_ptr = nullptr;
    // Qt has prepared COM for the thread of the user interface
    HRESULT status = CoCreateInstance(CLSID_WiaDevMgr2, nullptr, CLSCTX_LOCAL_SERVER, IID_PPV_ARGS(&manager_ptr));

    if (FAILED(status))
    {
        error = tr("The scan service of Windows does not answer.");

        return result;
    }

    const BSTR folder_ptr = SysAllocString(reinterpret_cast<const wchar_t *>(QDir::toNativeSeparators(folder).utf16()));
    const BSTR name_ptr = SysAllocString(reinterpret_cast<const wchar_t *>(name.utf16()));
    const HWND window = parent_ptr != nullptr ? reinterpret_cast<HWND>(parent_ptr->winId()) : nullptr;
    LONG count = 0;
    BSTR *files_ptr_ptr = nullptr;
    IWiaItem2 *item_ptr = nullptr;
    status = manager_ptr->GetImageDlg(0, nullptr, window, folder_ptr, name_ptr, &count, &files_ptr_ptr, &item_ptr);

    for (LONG i = 0; files_ptr_ptr != nullptr && i < count; ++i)
    {
        result.append(QString::fromWCharArray(files_ptr_ptr[i]));
        SysFreeString(files_ptr_ptr[i]);
    }

    CoTaskMemFree(files_ptr_ptr);
    SysFreeString(folder_ptr);
    SysFreeString(name_ptr);

    if (item_ptr != nullptr)
    {
        item_ptr->Release();
    }

    manager_ptr->Release();

    if (status == WIA_S_NO_DEVICE_AVAILABLE)
    {
        error = tr("Windows knows no scanner. Turn it on and add it in the settings of Windows under Bluetooth & devices > Printers & scanners.");
    }
    else if (status == WIA_ERROR_PAPER_EMPTY)
    {
        error = tr("There is no paper in the feeder of the scanner.");
    }
    else if (FAILED(status) && status != HRESULT_FROM_WIN32(ERROR_CANCELLED))
    {
        error = tr("The scanner reports an error (0x%1). Look whether it is turned on and connected.")
                    .arg(static_cast<quint32>(status), 8, 16, QLatin1Char('0'));
    }

    return result;
}
