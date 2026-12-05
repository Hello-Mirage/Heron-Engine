#pragma once

#include <QObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <QJsonObject>
#include <QByteArray>
#include <QHash>

class EditorWindow;

class HeronBridgeServer : public QObject
{
    Q_OBJECT
public:
    explicit HeronBridgeServer(EditorWindow* window, QObject* parent = nullptr);
    ~HeronBridgeServer() override = default;

    bool Start(quint16 port = 45123);
    quint16 Port() const { return m_Server.serverPort(); }

private slots:
    void OnNewConnection();
    void OnReadyRead();
    void OnDisconnected();

private:
    QJsonObject HandleRequest(const QString& method, const QString& path, const QJsonObject& body, int& outStatusCode);
    void SendHttpResponse(QTcpSocket* socket, int statusCode, const QJsonObject& json);

    EditorWindow* m_Window;
    QTcpServer m_Server;
    QHash<QTcpSocket*, QByteArray> m_Buffers;
};
