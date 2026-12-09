#include "HeronBridgeServer.h"
#include "EditorWindow.h"
#include "ViewportWidget.h"
#include "SceneHierarchyPanel.h"
#include "PropertiesPanel.h"

#include <Heron/Core/Log.h>
#include <Heron/Scene/Scene.h>
#include <Heron/Scene/Entity.h>
#include <Heron/Scene/Components.h>
#include <Heron/Scene/SceneSerializer.h>
#include <Heron/Scripting/ScriptRegistry.h>
#include <Heron/Renderer/Texture.h>

#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTabBar>
#include <QStatusBar>
#include <QFileInfo>
#include <glm/glm.hpp>

HeronBridgeServer::HeronBridgeServer(EditorWindow* window, QObject* parent)
    : QObject(parent), m_Window(window)
{
    connect(&m_Server, &QTcpServer::newConnection, this, &HeronBridgeServer::OnNewConnection);
}

bool HeronBridgeServer::Start(quint16 port)
{
    if (!m_Server.listen(QHostAddress::LocalHost, port)) {
        HRN_CORE_WARN("HeronBridgeServer: Failed to listen on 127.0.0.1:{0} - {1}", port, m_Server.errorString().toStdString());
        return false;
    }
    HRN_CORE_INFO("HeronBridgeServer: Listening on http://127.0.0.1:{0}", port);
    return true;
}

void HeronBridgeServer::OnNewConnection()
{
    while (QTcpSocket* socket = m_Server.nextPendingConnection()) {
        m_Buffers[socket] = QByteArray();
        connect(socket, &QTcpSocket::readyRead, this, &HeronBridgeServer::OnReadyRead);
        connect(socket, &QTcpSocket::disconnected, this, &HeronBridgeServer::OnDisconnected);
    }
}

void HeronBridgeServer::OnDisconnected()
{
    QTcpSocket* socket = qobject_cast<QTcpSocket*>(sender());
    if (!socket) return;
    m_Buffers.remove(socket);
    socket->deleteLater();
}

void HeronBridgeServer::OnReadyRead()
{
    QTcpSocket* socket = qobject_cast<QTcpSocket*>(sender());
    if (!socket) return;

    QByteArray& buf = m_Buffers[socket];
    buf.append(socket->readAll());

    int headerEnd = buf.indexOf("\r\n\r\n");
    if (headerEnd < 0) return;

    QByteArray headerBytes = buf.left(headerEnd);
    QList<QByteArray> lines = headerBytes.split('\n');
    if (lines.isEmpty()) return;

    QList<QByteArray> reqLine = lines[0].trimmed().split(' ');
    if (reqLine.size() < 2) return;

    QString method = QString::fromUtf8(reqLine[0]).toUpper();
    QString path = QString::fromUtf8(reqLine[1]);
    int qIdx = path.indexOf('?');
    if (qIdx >= 0) path = path.left(qIdx);

    int contentLength = 0;
    for (int i = 1; i < lines.size(); ++i) {
        QByteArray line = lines[i].trimmed();
        int colon = line.indexOf(':');
        if (colon > 0) {
            QString key = QString::fromUtf8(line.left(colon)).trimmed().toLower();
            if (key == "content-length") {
                contentLength = line.mid(colon + 1).trimmed().toInt();
            }
        }
    }

    int bodyStart = headerEnd + 4;
    if (buf.size() < bodyStart + contentLength) {
        return; // Wait for rest of body
    }

    QByteArray bodyBytes = buf.mid(bodyStart, contentLength);
    buf.remove(0, bodyStart + contentLength);

    QJsonObject bodyJson;
    if (!bodyBytes.isEmpty()) {
        QJsonDocument doc = QJsonDocument::fromJson(bodyBytes);
        if (doc.isObject()) bodyJson = doc.object();
    }

    int statusCode = 200;
    QJsonObject response = HandleRequest(method, path, bodyJson, statusCode);
    SendHttpResponse(socket, statusCode, response);
}

void HeronBridgeServer::SendHttpResponse(QTcpSocket* socket, int statusCode, const QJsonObject& json)
{
    QByteArray payload = QJsonDocument(json).toJson(QJsonDocument::Compact);
    QByteArray statusText = (statusCode == 200) ? "OK" : (statusCode == 404 ? "Not Found" : "Bad Request");

    QByteArray resp;
    resp.append("HTTP/1.1 " + QByteArray::number(statusCode) + " " + statusText + "\r\n");
    resp.append("Content-Type: application/json\r\n");
    resp.append("Content-Length: " + QByteArray::number(payload.size()) + "\r\n");
    resp.append("Connection: close\r\n");
    resp.append("\r\n");
    resp.append(payload);

    socket->write(resp);
    socket->flush();
    socket->disconnectFromHost();
}

static Heron::Entity FindEntityFromRequest(Heron::Scene* scene, const QJsonObject& body)
{
    if (!scene) return {};
    if (body.contains("id")) {
        entt::entity id = (entt::entity)(uint32_t)body.value("id").toInt(-1);
        if (scene->GetRegistry().valid(id)) {
            return Heron::Entity{ id, scene };
        }
    }
    if (body.contains("name")) {
        return scene->FindEntityByName(body.value("name").toString().toStdString());
    }
    return {};
}

static QJsonArray Vec3ToJson(const float v[3])
{
    return QJsonArray{ v[0], v[1], v[2] };
}

static void ReadVec3(const QJsonArray& arr, float out[3])
{
    if (arr.size() >= 3) {
        out[0] = (float)arr[0].toDouble(out[0]);
        out[1] = (float)arr[1].toDouble(out[1]);
        out[2] = (float)arr[2].toDouble(out[2]);
    }
}

static QString PrimitiveToString(Heron::PrimitiveType type)
{
    switch (type) {
        case Heron::PrimitiveType::Cube:     return "Cube";
        case Heron::PrimitiveType::Plane:    return "Plane";
        case Heron::PrimitiveType::Cylinder: return "Cylinder";
        case Heron::PrimitiveType::Sphere:   return "Sphere";
        case Heron::PrimitiveType::Custom:   return "Custom";
        default:                             return "None";
    }
}

static Heron::PrimitiveType StringToPrimitive(const QString& s)
{
    QString lower = s.trimmed().toLower();
    if (lower == "cube")     return Heron::PrimitiveType::Cube;
    if (lower == "plane")    return Heron::PrimitiveType::Plane;
    if (lower == "cylinder") return Heron::PrimitiveType::Cylinder;
    if (lower == "sphere")   return Heron::PrimitiveType::Sphere;
    if (lower == "custom")   return Heron::PrimitiveType::Custom;
    return Heron::PrimitiveType::None;
}

QJsonObject HeronBridgeServer::HandleRequest(const QString& method, const QString& path, const QJsonObject& body, int& outStatusCode)
{
    Heron::Scene* scene = m_Window->m_Viewport->GetScene();

    if (method == "GET" && path == "/status") {
        QJsonObject res;
        res["ok"] = true;
        res["state"] = (m_Window->m_Viewport->GetSceneState() == ViewportWidget::SceneState::Play) ? "Play" : "Edit";
        res["viewMode"] = (m_Window->m_Viewport->GetViewMode() == ViewportWidget::ViewMode::Game) ? "Game" : "Scene";
        res["scenePath"] = m_Window->m_CurrentScenePath;
        int count = 0;
        if (scene) {
            auto view = scene->GetRegistry().view<Heron::TagComponent>();
            for (auto e : view) { (void)e; count++; }
        }
        res["entityCount"] = count;
        return res;
    }

    if (method == "GET" && path == "/scripts") {
        QJsonArray arr;
        for (const auto& name : Heron::ScriptRegistry::GetRegisteredNames()) {
            arr.append(QString::fromStdString(name));
        }
        return QJsonObject{ {"ok", true}, {"scripts", arr} };
    }

    if (method == "GET" && path == "/scene") {
        QJsonArray entities;
        if (scene) {
            auto& reg = scene->GetRegistry();
            auto view = reg.view<Heron::TagComponent>();
            for (auto e : view) {
                Heron::Entity ent{ e, scene };
                QJsonObject obj;
                obj["id"] = (qint64)(uint32_t)e;
                obj["name"] = QString::fromStdString(ent.GetComponent<Heron::TagComponent>().Tag);

                if (ent.HasComponent<Heron::TransformComponent>()) {
                    auto& tc = ent.GetComponent<Heron::TransformComponent>();
                    obj["position"] = Vec3ToJson(tc.Translation);
                    obj["rotationDeg"] = QJsonArray{
                        glm::degrees(tc.Rotation[0]),
                        glm::degrees(tc.Rotation[1]),
                        glm::degrees(tc.Rotation[2])
                    };
                    obj["scale"] = Vec3ToJson(tc.Scale);
                }

                QJsonArray comps;
                if (ent.HasComponent<Heron::MeshComponent>()) {
                    auto& mc = ent.GetComponent<Heron::MeshComponent>();
                    comps.append("Mesh:" + PrimitiveToString(mc.Type));
                }
                if (ent.HasComponent<Heron::RigidBody3DComponent>()) comps.append("RigidBody3D");
                if (ent.HasComponent<Heron::BoxCollider3DComponent>()) comps.append("BoxCollider3D");
                if (ent.HasComponent<Heron::SphereCollider3DComponent>()) comps.append("SphereCollider3D");
                if (ent.HasComponent<Heron::CapsuleCollider3DComponent>()) comps.append("CapsuleCollider3D");
                if (ent.HasComponent<Heron::CameraComponent>()) comps.append("Camera");
                if (ent.HasComponent<Heron::LightComponent>()) comps.append("Light");
                if (ent.HasComponent<Heron::EnvironmentComponent>()) comps.append("Environment");
                if (ent.HasComponent<Heron::ParticleEmitterComponent>()) comps.append("ParticleEmitter");
                if (ent.HasComponent<Heron::SkyboxComponent>()) comps.append("Skybox");
                if (ent.HasComponent<Heron::AudioComponent>()) comps.append("Audio");
                if (ent.HasComponent<Heron::TerrainComponent>()) comps.append("Terrain");
                if (ent.HasComponent<Heron::UIWidgetComponent>()) comps.append("UIWidget");
                if (ent.HasComponent<Heron::LuaScriptComponent>()) {
                    auto& lsc = ent.GetComponent<Heron::LuaScriptComponent>();
                    comps.append("Lua:" + QString::fromStdString(lsc.ScriptPath));
                }
                if (ent.HasComponent<Heron::NativeScriptComponent>()) {
                    auto& nsc = ent.GetComponent<Heron::NativeScriptComponent>();
                    comps.append("Script:" + QString::fromStdString(nsc.ScriptName));
                }
                obj["components"] = comps;
                entities.append(obj);
            }
        }
        return QJsonObject{ {"ok", true}, {"entities", entities} };
    }

    if (method == "POST" && path == "/entity/create") {
        if (!scene) {
            outStatusCode = 400;
            return QJsonObject{ {"ok", false}, {"error", "No active scene"} };
        }
        QString name = body.value("name").toString("Entity");
        Heron::Entity ent = scene->CreateEntity(name.toStdString());

        auto& tc = ent.GetComponent<Heron::TransformComponent>();
        if (body.contains("position") && body["position"].isArray()) ReadVec3(body["position"].toArray(), tc.Translation);
        if (body.contains("rotationDeg") && body["rotationDeg"].isArray()) {
            float deg[3] = { 0, 0, 0 };
            ReadVec3(body["rotationDeg"].toArray(), deg);
            tc.Rotation[0] = glm::radians(deg[0]);
            tc.Rotation[1] = glm::radians(deg[1]);
            tc.Rotation[2] = glm::radians(deg[2]);
        }
        if (body.contains("scale") && body["scale"].isArray()) ReadVec3(body["scale"].toArray(), tc.Scale);

        QString primStr = body.value("primitive").toString("None");
        Heron::PrimitiveType prim = StringToPrimitive(primStr);
        if (prim != Heron::PrimitiveType::None) {
            auto& mc = ent.AddComponent<Heron::MeshComponent>(prim);
            if (body.contains("color") && body["color"].isArray()) {
                QJsonArray ca = body["color"].toArray();
                for (int i = 0; i < 4 && i < ca.size(); ++i) mc.Color[i] = (float)ca[i].toDouble(mc.Color[i]);
            }
            if (body.contains("modelPath")) mc.ModelPath = body.value("modelPath").toString().toStdString();
            if (body.contains("texturePath")) {
                mc.TexturePath = body.value("texturePath").toString().toStdString();
                if (!mc.TexturePath.empty()) mc.Texture = Heron::Texture2D::Create(mc.TexturePath);
            }
        }

        m_Window->m_HierarchyPanel->UpdateHierarchy();
        m_Window->m_Viewport->SetSelectedEntity(ent);
        m_Window->m_PropertiesPanel->SetEntity(ent);
        m_Window->m_Viewport->update();

        return QJsonObject{
            {"ok", true},
            {"id", (qint64)(uint32_t)(entt::entity)ent},
            {"name", QString::fromStdString(ent.GetComponent<Heron::TagComponent>().Tag)}
        };
    }

    if (method == "POST" && path == "/entity/delete") {
        Heron::Entity ent = FindEntityFromRequest(scene, body);
        if (!ent) {
            outStatusCode = 404;
            return QJsonObject{ {"ok", false}, {"error", "Entity not found"} };
        }
        scene->DestroyEntity(ent);
        m_Window->m_Viewport->SetSelectedEntity({});
        m_Window->m_PropertiesPanel->SetEntity({});
        m_Window->m_HierarchyPanel->UpdateHierarchy();
        m_Window->m_Viewport->update();
        return QJsonObject{ {"ok", true} };
    }

    if (method == "POST" && path == "/entity/select") {
        Heron::Entity ent = FindEntityFromRequest(scene, body);
        if (!ent) {
            outStatusCode = 404;
            return QJsonObject{ {"ok", false}, {"error", "Entity not found"} };
        }
        m_Window->m_Viewport->SetSelectedEntity(ent);
        m_Window->m_PropertiesPanel->SetEntity(ent);
        return QJsonObject{ {"ok", true} };
    }

    if (method == "POST" && path == "/entity/transform") {
        Heron::Entity ent = FindEntityFromRequest(scene, body);
        if (!ent) {
            outStatusCode = 404;
            return QJsonObject{ {"ok", false}, {"error", "Entity not found"} };
        }
        auto& tc = ent.GetComponent<Heron::TransformComponent>();
        if (body.contains("position") && body["position"].isArray()) ReadVec3(body["position"].toArray(), tc.Translation);
        if (body.contains("rotationDeg") && body["rotationDeg"].isArray()) {
            float deg[3] = { glm::degrees(tc.Rotation[0]), glm::degrees(tc.Rotation[1]), glm::degrees(tc.Rotation[2]) };
            ReadVec3(body["rotationDeg"].toArray(), deg);
            tc.Rotation[0] = glm::radians(deg[0]);
            tc.Rotation[1] = glm::radians(deg[1]);
            tc.Rotation[2] = glm::radians(deg[2]);
        }
        if (body.contains("scale") && body["scale"].isArray()) ReadVec3(body["scale"].toArray(), tc.Scale);

        m_Window->m_PropertiesPanel->UpdateValues();
        m_Window->m_Viewport->update();
        return QJsonObject{ {"ok", true} };
    }

    if (method == "POST" && path == "/entity/component") {
        Heron::Entity ent = FindEntityFromRequest(scene, body);
        if (!ent) {
            outStatusCode = 404;
            return QJsonObject{ {"ok", false}, {"error", "Entity not found"} };
        }
        QString comp = body.value("component").toString().trimmed();
        QJsonObject props = body.value("properties").toObject();

        if (comp == "RigidBody3D") {
            auto& rb = ent.HasComponent<Heron::RigidBody3DComponent>()
                ? ent.GetComponent<Heron::RigidBody3DComponent>()
                : ent.AddComponent<Heron::RigidBody3DComponent>();
            QString typeStr = props.value("type").toString("Dynamic").toLower();
            rb.Type = (typeStr == "static") ? b3_staticBody : b3_dynamicBody;
            if (props.contains("fixedRotation")) rb.FixedRotation = props.value("fixedRotation").toBool();
            if (props.contains("linearDamping")) rb.LinearDamping = (float)props.value("linearDamping").toDouble(rb.LinearDamping);
            if (props.contains("angularDamping")) rb.AngularDamping = (float)props.value("angularDamping").toDouble(rb.AngularDamping);
            if (props.contains("gravityScale")) rb.GravityScale = (float)props.value("gravityScale").toDouble(rb.GravityScale);
        } else if (comp == "Mesh") {
            auto& mc = ent.HasComponent<Heron::MeshComponent>()
                ? ent.GetComponent<Heron::MeshComponent>()
                : ent.AddComponent<Heron::MeshComponent>();
            if (props.contains("type")) mc.Type = StringToPrimitive(props.value("type").toString());
            if (props.contains("color") && props["color"].isArray()) {
                QJsonArray ca = props["color"].toArray();
                for (int i = 0; i < 4 && i < ca.size(); ++i) mc.Color[i] = (float)ca[i].toDouble(mc.Color[i]);
            }
            if (props.contains("modelPath")) mc.ModelPath = props.value("modelPath").toString().toStdString();
            if (props.contains("texturePath")) {
                mc.TexturePath = props.value("texturePath").toString().toStdString();
                mc.Texture = mc.TexturePath.empty() ? nullptr : Heron::Texture2D::Create(mc.TexturePath);
            }
            if (props.contains("metallic")) mc.Metallic = std::clamp((float)props.value("metallic").toDouble(mc.Metallic), 0.0f, 1.0f);
            if (props.contains("roughness")) mc.Roughness = std::clamp((float)props.value("roughness").toDouble(mc.Roughness), 0.04f, 1.0f);
            if (props.contains("emissiveColor") && props["emissiveColor"].isArray()) ReadVec3(props["emissiveColor"].toArray(), mc.EmissiveColor);
            if (props.contains("emissiveIntensity")) mc.EmissiveIntensity = std::max(0.0f, (float)props.value("emissiveIntensity").toDouble(mc.EmissiveIntensity));
            if (props.contains("castShadows")) mc.CastShadows = props.value("castShadows").toBool(mc.CastShadows);
            if (props.contains("doubleSided")) mc.DoubleSided = props.value("doubleSided").toBool(mc.DoubleSided);
        } else if (comp == "BoxCollider3D") {
            auto& bc = ent.HasComponent<Heron::BoxCollider3DComponent>()
                ? ent.GetComponent<Heron::BoxCollider3DComponent>()
                : ent.AddComponent<Heron::BoxCollider3DComponent>();
            if (props.contains("size") && props["size"].isArray()) {
                float s[3] = { 1, 1, 1 };
                ReadVec3(props["size"].toArray(), s);
                bc.HalfSize[0] = s[0] * 0.5f;
                bc.HalfSize[1] = s[1] * 0.5f;
                bc.HalfSize[2] = s[2] * 0.5f;
            }
            if (props.contains("isTrigger")) bc.IsTrigger = props.value("isTrigger").toBool(bc.IsTrigger);
            if (props.contains("friction")) bc.Friction = (float)props.value("friction").toDouble(bc.Friction);
            if (props.contains("restitution")) bc.Restitution = (float)props.value("restitution").toDouble(bc.Restitution);
        } else if (comp == "SphereCollider3D") {
            auto& sc = ent.HasComponent<Heron::SphereCollider3DComponent>()
                ? ent.GetComponent<Heron::SphereCollider3DComponent>()
                : ent.AddComponent<Heron::SphereCollider3DComponent>();
            if (props.contains("radius")) sc.Radius = (float)props.value("radius").toDouble(sc.Radius);
            if (props.contains("isTrigger")) sc.IsTrigger = props.value("isTrigger").toBool(sc.IsTrigger);
            if (props.contains("friction")) sc.Friction = (float)props.value("friction").toDouble(sc.Friction);
            if (props.contains("restitution")) sc.Restitution = (float)props.value("restitution").toDouble(sc.Restitution);
        } else if (comp == "CapsuleCollider3D") {
            auto& cc = ent.HasComponent<Heron::CapsuleCollider3DComponent>()
                ? ent.GetComponent<Heron::CapsuleCollider3DComponent>()
                : ent.AddComponent<Heron::CapsuleCollider3DComponent>();
            if (props.contains("radius")) cc.Radius = (float)props.value("radius").toDouble(cc.Radius);
            if (props.contains("height")) cc.Height = (float)props.value("height").toDouble(cc.Height);
            if (props.contains("isTrigger")) cc.IsTrigger = props.value("isTrigger").toBool(cc.IsTrigger);
            if (props.contains("friction")) cc.Friction = (float)props.value("friction").toDouble(cc.Friction);
            if (props.contains("restitution")) cc.Restitution = (float)props.value("restitution").toDouble(cc.Restitution);
        } else if (comp == "Camera") {
            auto& cc = ent.HasComponent<Heron::CameraComponent>()
                ? ent.GetComponent<Heron::CameraComponent>()
                : ent.AddComponent<Heron::CameraComponent>();
            if (props.contains("primary")) cc.Primary = props.value("primary").toBool();
            if (props.contains("fov")) cc.FOV = (float)props.value("fov").toDouble(cc.FOV);
            if (props.contains("nearClip")) cc.NearClip = (float)props.value("nearClip").toDouble(cc.NearClip);
            if (props.contains("farClip")) cc.FarClip = (float)props.value("farClip").toDouble(cc.FarClip);
        } else if (comp == "Light") {
            auto& lc = ent.HasComponent<Heron::LightComponent>()
                ? ent.GetComponent<Heron::LightComponent>()
                : ent.AddComponent<Heron::LightComponent>();
            if (props.contains("type")) {
                QString t = props.value("type").toString().trimmed().toLower();
                lc.Type = (t == "point") ? Heron::LightType::Point : Heron::LightType::Directional;
            }
            if (props.contains("intensity")) lc.Intensity = (float)props.value("intensity").toDouble(lc.Intensity);
            if (props.contains("range")) lc.Range = (float)props.value("range").toDouble(lc.Range);
            if (props.contains("castShadows")) lc.CastShadows = props.value("castShadows").toBool(lc.CastShadows);
            if (props.contains("color") && props["color"].isArray()) ReadVec3(props["color"].toArray(), lc.Color);
        } else if (comp == "Environment") {
            auto& env = ent.HasComponent<Heron::EnvironmentComponent>()
                ? ent.GetComponent<Heron::EnvironmentComponent>()
                : ent.AddComponent<Heron::EnvironmentComponent>();
            if (props.contains("ambientColor") && props["ambientColor"].isArray()) ReadVec3(props["ambientColor"].toArray(), env.AmbientColor);
            if (props.contains("ambientIntensity")) env.AmbientIntensity = (float)props.value("ambientIntensity").toDouble(env.AmbientIntensity);
            if (props.contains("fogEnabled")) env.FogEnabled = props.value("fogEnabled").toBool(env.FogEnabled);
            if (props.contains("fogColor") && props["fogColor"].isArray()) ReadVec3(props["fogColor"].toArray(), env.FogColor);
            if (props.contains("fogDensity")) env.FogDensity = (float)props.value("fogDensity").toDouble(env.FogDensity);
            if (props.contains("exposure")) env.Exposure = (float)props.value("exposure").toDouble(env.Exposure);
        } else if (comp == "ParticleEmitter") {
            auto& pe = ent.HasComponent<Heron::ParticleEmitterComponent>()
                ? ent.GetComponent<Heron::ParticleEmitterComponent>()
                : ent.AddComponent<Heron::ParticleEmitterComponent>();
            if (props.contains("playing")) pe.Playing = props.value("playing").toBool(pe.Playing);
            if (props.contains("loop")) pe.Loop = props.value("loop").toBool(pe.Loop);
            if (props.contains("emitRate")) pe.EmitRate = (float)props.value("emitRate").toDouble(pe.EmitRate);
            if (props.contains("maxParticles")) pe.MaxParticles = props.value("maxParticles").toInt(pe.MaxParticles);
            if (props.contains("lifetime")) pe.Lifetime = (float)props.value("lifetime").toDouble(pe.Lifetime);
            if (props.contains("startSize")) pe.StartSize = (float)props.value("startSize").toDouble(pe.StartSize);
            if (props.contains("endSize")) pe.EndSize = (float)props.value("endSize").toDouble(pe.EndSize);
            if (props.contains("gravity")) pe.Gravity = (float)props.value("gravity").toDouble(pe.Gravity);
            if (props.contains("additive")) pe.Additive = props.value("additive").toBool(pe.Additive);
            if (props.contains("velocity") && props["velocity"].isArray()) ReadVec3(props["velocity"].toArray(), pe.Velocity);
            if (props.contains("spread") && props["spread"].isArray()) ReadVec3(props["spread"].toArray(), pe.VelocitySpread);
            if (props.contains("startColor") && props["startColor"].isArray()) {
                QJsonArray ca = props["startColor"].toArray();
                for (int i = 0; i < 4 && i < ca.size(); ++i) pe.StartColor[i] = (float)ca[i].toDouble(pe.StartColor[i]);
            }
            if (props.contains("endColor") && props["endColor"].isArray()) {
                QJsonArray ca = props["endColor"].toArray();
                for (int i = 0; i < 4 && i < ca.size(); ++i) pe.EndColor[i] = (float)ca[i].toDouble(pe.EndColor[i]);
            }
        } else if (comp == "NativeScript") {
            auto& nsc = ent.HasComponent<Heron::NativeScriptComponent>()
                ? ent.GetComponent<Heron::NativeScriptComponent>()
                : ent.AddComponent<Heron::NativeScriptComponent>();
            if (props.contains("scriptName")) nsc.ScriptName = props.value("scriptName").toString().toStdString();
        } else if (comp == "Skybox") {
            auto& sc = ent.HasComponent<Heron::SkyboxComponent>()
                ? ent.GetComponent<Heron::SkyboxComponent>()
                : ent.AddComponent<Heron::SkyboxComponent>();
            sc.TexturePaths[0] = props.value("right").toString("D:/Heron-Engine/Skyboxdefault/r.png").toStdString();
            sc.TexturePaths[1] = props.value("left").toString("D:/Heron-Engine/Skyboxdefault/L.png").toStdString();
            sc.TexturePaths[2] = props.value("top").toString("D:/Heron-Engine/Skyboxdefault/t.png").toStdString();
            sc.TexturePaths[3] = props.value("bottom").toString("D:/Heron-Engine/Skyboxdefault/bottom.png").toStdString();
            sc.TexturePaths[4] = props.value("front").toString("D:/Heron-Engine/Skyboxdefault/f.png").toStdString();
            sc.TexturePaths[5] = props.value("back").toString("D:/Heron-Engine/Skyboxdefault/b.png").toStdString();
            sc.Texture = nullptr;
        } else if (comp == "Audio") {
            auto& ac = ent.HasComponent<Heron::AudioComponent>()
                ? ent.GetComponent<Heron::AudioComponent>()
                : ent.AddComponent<Heron::AudioComponent>();
            if (props.contains("play")) ac.Play = props.value("play").toBool();
            if (props.contains("shuffle")) ac.Shuffle = props.value("shuffle").toBool();
            if (props.contains("loop")) ac.Loop = props.value("loop").toBool();
            if (props.contains("volume")) ac.Volume = (float)props.value("volume").toDouble(ac.Volume);
            if (props.contains("pitch")) ac.Pitch = (float)props.value("pitch").toDouble(ac.Pitch);
            if (props.contains("spatial3D")) ac.Spatial3D = props.value("spatial3D").toBool();
            if (props.contains("minDistance")) ac.MinDistance = (float)props.value("minDistance").toDouble(ac.MinDistance);
            if (props.contains("maxDistance")) ac.MaxDistance = (float)props.value("maxDistance").toDouble(ac.MaxDistance);
            if (props.contains("paths") && props["paths"].isArray()) {
                ac.AudioPaths.clear();
                for (const auto& v : props["paths"].toArray()) ac.AudioPaths.push_back(v.toString().toStdString());
            }
        } else if (comp == "LuaScript") {
            auto& lsc = ent.HasComponent<Heron::LuaScriptComponent>()
                ? ent.GetComponent<Heron::LuaScriptComponent>()
                : ent.AddComponent<Heron::LuaScriptComponent>();
            if (props.contains("scriptPath")) lsc.ScriptPath = props.value("scriptPath").toString().toStdString();
            if (props.contains("enabled")) lsc.Enabled = props.value("enabled").toBool();
        } else if (comp == "Terrain") {
            auto& tc = ent.HasComponent<Heron::TerrainComponent>()
                ? ent.GetComponent<Heron::TerrainComponent>()
                : ent.AddComponent<Heron::TerrainComponent>();
            if (props.contains("size")) tc.Size = (float)props.value("size").toDouble(tc.Size);
            if (props.contains("heightScale")) tc.HeightScale = (float)props.value("heightScale").toDouble(tc.HeightScale);
            if (props.contains("resolution")) tc.Resolution = props.value("resolution").toInt(tc.Resolution);
            if (props.contains("textureTiling")) tc.TextureTiling = (float)props.value("textureTiling").toDouble(tc.TextureTiling);
            tc.Mesh = nullptr;
        } else if (comp == "UIWidget") {
            auto& ui = ent.HasComponent<Heron::UIWidgetComponent>()
                ? ent.GetComponent<Heron::UIWidgetComponent>()
                : ent.AddComponent<Heron::UIWidgetComponent>();
            if (props.contains("type")) {
                if (props["type"].isString()) {
                    QString t = props.value("type").toString().trimmed().toLower();
                    if (t == "panel") ui.Type = Heron::UIWidgetType::Panel;
                    else if (t == "progressbar" || t == "bar" || t == "progress_bar") ui.Type = Heron::UIWidgetType::ProgressBar;
                    else if (t == "crosshair") ui.Type = Heron::UIWidgetType::Crosshair;
                    else ui.Type = Heron::UIWidgetType::Text;
                } else {
                    ui.Type = (Heron::UIWidgetType)props.value("type").toInt((int)ui.Type);
                }
            }
            if (props.contains("text")) ui.Text = props.value("text").toString().toStdString();
            if (props.contains("position") && props["position"].isArray()) {
                QJsonArray arr = props["position"].toArray();
                if (arr.size() >= 2) {
                    ui.Position[0] = (float)arr[0].toDouble(ui.Position[0]);
                    ui.Position[1] = (float)arr[1].toDouble(ui.Position[1]);
                }
            }
            if (props.contains("size") && props["size"].isArray()) {
                QJsonArray arr = props["size"].toArray();
                if (arr.size() >= 2) {
                    ui.Size[0] = (float)arr[0].toDouble(ui.Size[0]);
                    ui.Size[1] = (float)arr[1].toDouble(ui.Size[1]);
                }
            }
            if (props.contains("fontSize")) ui.FontSize = (float)props.value("fontSize").toDouble(ui.FontSize);
            if (props.contains("value")) ui.Value = (float)props.value("value").toDouble(ui.Value);
            if (props.contains("visible")) ui.Visible = props.value("visible").toBool(ui.Visible);
            if (props.contains("color") && props["color"].isArray()) {
                QJsonArray ca = props["color"].toArray();
                for (int i = 0; i < 4 && i < ca.size(); ++i) ui.Color[i] = (float)ca[i].toDouble(ui.Color[i]);
            }
        } else {
            outStatusCode = 400;
            return QJsonObject{ {"ok", false}, {"error", "Unknown component: " + comp} };
        }

        m_Window->m_PropertiesPanel->SetEntity(ent);
        m_Window->m_Viewport->update();
        return QJsonObject{ {"ok", true} };
    }

    if (method == "POST" && path == "/scene/new") {
        m_Window->OnNewScene();
        return QJsonObject{ {"ok", true} };
    }

    if (method == "POST" && path == "/scene/open") {
        QString filePath = body.value("path").toString();
        if (filePath.isEmpty() || !QFileInfo::exists(filePath)) {
            outStatusCode = 400;
            return QJsonObject{ {"ok", false}, {"error", "Scene file not found"} };
        }
        m_Window->OnNewScene();
        Heron::SceneSerializer serializer(m_Window->m_Viewport->GetSceneRef());
        serializer.Deserialize(filePath.toStdString());
        m_Window->m_CurrentScenePath = filePath;
        m_Window->m_HierarchyPanel->SetSceneRef(m_Window->m_Viewport->GetSceneRef());
        m_Window->m_PropertiesPanel->SetEntity({});
        m_Window->UpdateWindowTitle();
        return QJsonObject{ {"ok", true}, {"path", filePath} };
    }

    if (method == "POST" && path == "/scene/save") {
        QString filePath = body.value("path").toString(m_Window->m_CurrentScenePath);
        if (filePath.isEmpty()) {
            outStatusCode = 400;
            return QJsonObject{ {"ok", false}, {"error", "No scene path provided"} };
        }
        Heron::SceneSerializer serializer(m_Window->m_Viewport->GetSceneRef());
        serializer.Serialize(filePath.toStdString());
        m_Window->m_CurrentScenePath = filePath;
        m_Window->UpdateWindowTitle();
        m_Window->statusBar()->showMessage(QString("Saved %1").arg(QFileInfo(filePath).fileName()), 4000);
        return QJsonObject{ {"ok", true}, {"path", filePath} };
    }

    if (method == "POST" && path == "/editor/play") {
        m_Window->m_Viewport->SetSceneState(ViewportWidget::SceneState::Play);
        m_Window->UpdatePlayStateUI(true);
        return QJsonObject{ {"ok", true}, {"state", "Play"} };
    }

    if (method == "POST" && path == "/editor/stop") {
        m_Window->m_Viewport->SetSceneState(ViewportWidget::SceneState::Edit);
        m_Window->UpdatePlayStateUI(false);
        return QJsonObject{ {"ok", true}, {"state", "Edit"} };
    }

    if (method == "POST" && path == "/editor/view") {
        QString mode = body.value("mode").toString("Scene").toLower();
        m_Window->m_ViewTabBar->setCurrentIndex(mode == "game" ? 1 : 0);
        return QJsonObject{ {"ok", true}, {"viewMode", mode == "game" ? "Game" : "Scene"} };
    }

    if (method == "POST" && path == "/editor/compile") {
        m_Window->OnCompile();
        return QJsonObject{ {"ok", true} };
    }

    if (method == "POST" && path == "/editor/export") {
        QString destDir = body.value("directory").toString();
        QString gameName = body.value("name").toString("HeronGame");
        if (destDir.isEmpty()) {
            outStatusCode = 400;
            return QJsonObject{ {"ok", false}, {"error", "directory is required"} };
        }
        bool ok = m_Window->ExportGameToDirectory(destDir, gameName);
        if (!ok) {
            outStatusCode = 500;
            return QJsonObject{ {"ok", false}, {"error", "Export failed"} };
        }
        return QJsonObject{ {"ok", true}, {"directory", destDir}, {"executable", gameName + ".exe"} };
    }

    if (method == "POST" && path == "/prefab/save") {
        Heron::Entity ent = FindEntityFromRequest(scene, body);
        if (!ent) {
            outStatusCode = 404;
            return QJsonObject{ {"ok", false}, {"error", "Entity not found"} };
        }
        QString defaultName = ent.HasComponent<Heron::TagComponent>()
            ? QString::fromStdString(ent.GetComponent<Heron::TagComponent>().Tag)
            : "Prefab";
        QString filePath = body.value("path").toString("assets/prefabs/" + defaultName + ".heronprefab");
        Heron::SceneSerializer serializer(m_Window->m_Viewport->GetSceneRef());
        bool ok = serializer.SerializePrefab(ent, filePath.toStdString());
        if (!ok) {
            outStatusCode = 500;
            return QJsonObject{ {"ok", false}, {"error", "Failed to save prefab"} };
        }
        if (m_Window->m_ContentBrowser) m_Window->m_ContentBrowser->Refresh();
        return QJsonObject{ {"ok", true}, {"path", filePath} };
    }

    if (method == "POST" && path == "/prefab/instantiate") {
        if (!scene) {
            outStatusCode = 400;
            return QJsonObject{ {"ok", false}, {"error", "No active scene"} };
        }
        QString filePath = body.value("path").toString();
        if (filePath.isEmpty() || !QFileInfo::exists(filePath)) {
            outStatusCode = 404;
            return QJsonObject{ {"ok", false}, {"error", "Prefab file not found"} };
        }
        bool hasPos = body.contains("position") && body["position"].isArray();
        float pos[3] = { 0, 0, 0 };
        if (hasPos) ReadVec3(body["position"].toArray(), pos);

        Heron::SceneSerializer serializer(m_Window->m_Viewport->GetSceneRef());
        Heron::Entity spawned = serializer.InstantiatePrefab(filePath.toStdString(), pos[0], pos[1], pos[2], hasPos);
        if (!spawned) {
            outStatusCode = 500;
            return QJsonObject{ {"ok", false}, {"error", "Failed to instantiate prefab"} };
        }
        m_Window->m_HierarchyPanel->UpdateHierarchy();
        m_Window->m_HierarchyPanel->SelectEntity(spawned);
        m_Window->m_Viewport->SetSelectedEntity(spawned);
        m_Window->m_PropertiesPanel->SetEntity(spawned);
        m_Window->m_Viewport->update();

        QString tag = spawned.HasComponent<Heron::TagComponent>()
            ? QString::fromStdString(spawned.GetComponent<Heron::TagComponent>().Tag)
            : "";
        return QJsonObject{ {"ok", true}, {"id", (int)(uint32_t)(entt::entity)spawned}, {"name", tag} };
    }

    outStatusCode = 404;
    return QJsonObject{ {"ok", false}, {"error", "Unknown endpoint: " + method + " " + path} };
}
