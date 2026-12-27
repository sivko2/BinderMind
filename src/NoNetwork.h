#pragma once

#include <QNetworkAccessManager>
#include <QQmlNetworkAccessManagerFactory>

// Network access of the user interface: there is none. Only ModelStore talks to a server.
class NoNetworkFactory : public QQmlNetworkAccessManagerFactory
{
public:
    /*
     * Creates a network access that refuses every address.
     *
     * Parameters:
     * - parent_ptr: Owning QObject.
     *
     * Returns: Network access.
     */
    QNetworkAccessManager *create(QObject *parent_ptr) override;
};
