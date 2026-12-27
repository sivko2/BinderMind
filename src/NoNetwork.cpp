#include "NoNetwork.h"

#include <QNetworkReply>

// Refuses every request
class NoNetworkManager : public QNetworkAccessManager
{
public:
    using QNetworkAccessManager::QNetworkAccessManager;

protected:
    /*
     * Answers a request with an error.
     *
     * Parameters:
     * - operation: Kind of request.
     * - request: Request.
     * - data_ptr: Data to send.
     *
     * Returns: Failed reply.
     */
    QNetworkReply *createRequest(Operation operation, const QNetworkRequest &request, QIODevice *data_ptr) override
    {
        QNetworkRequest refused(request);
        // No server and no file: this kind of address does not exist
        refused.setUrl(QUrl(QStringLiteral("refused:")));

        return QNetworkAccessManager::createRequest(operation, refused, data_ptr);
    }
};

QNetworkAccessManager *NoNetworkFactory::create(QObject *parent_ptr)
{
    return new NoNetworkManager(parent_ptr);
}
