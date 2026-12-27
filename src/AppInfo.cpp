#include "AppInfo.h"

#include "BinderMind_buildrun.h"

#include <QDate>

/*
 * Creates the information object.
 *
 * Parameters:
 * - parent_ptr: Owning QObject.
 */
AppInfo::AppInfo(QObject *parent_ptr)
    : QObject(parent_ptr)
{
}

/*
 * Returns: Short application name ("BinderMind").
 */
QString AppInfo::name() const
{
    return QStringLiteral("BinderMind");
}

/*
 * Returns: Product name ("BinderMind - Knowledge Management System with AI").
 */
QString AppInfo::productName() const
{
    return QStringLiteral("BinderMind - Knowledge Management System with AI");
}

/*
 * Returns: Version text "[MAJOR].[MINOR]-b[BUILDRUN]".
 */
QString AppInfo::version() const
{
    return QStringLiteral("%1.%2-b%3").arg(BINDERMIND_VERSION_MAJOR).arg(BINDERMIND_VERSION_MINOR).arg(BINDERMIND_BUILDRUN);
}

/*
 * Returns: Title "BinderMind - Knowledge Management System with AI v[MAJOR].[MINOR]-b[BUILDRUN]".
 */
QString AppInfo::fullTitle() const
{
    return productName() + QStringLiteral(" v") + version();
}

/*
 * Returns: Company name.
 */
QString AppInfo::company() const
{
    return QStringLiteral("Pronic Apps, Roman Verhovšek s.p.");
}

/*
 * Returns: Copyright line.
 */
QString AppInfo::copyright() const
{
    return tr("Copyright © %1 %2 All rights reserved.").arg(QDate::currentDate().year()).arg(company());
}

/*
 * Returns: Version of the Qt run-time.
 */
QString AppInfo::qtVersion() const
{
    return QString::fromLatin1(qVersion());
}

/*
 * Returns: Meaning of the name BinderMind.
 */
QString AppInfo::tagline() const
{
    return tr("Quiet shelf that remembers everything.");
}

/*
 * Returns: Build run number.
 */
int AppInfo::buildRun() const
{
    return BINDERMIND_BUILDRUN;
}
