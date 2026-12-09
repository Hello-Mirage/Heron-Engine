#include <glad/gl.h>
#include "ViewportWidget.h"
#include <QPainter>
#include <Heron/Scene/SceneSerializer.h>
#include <windows.h>
#include <QMenu>
#include <QAction>
#include <QCursor>
#ifndef HERON_RUNTIME_ONLY
#include "TerrainEditorPanel.h"
#endif
#include <QMouseEvent>
#include <QWheelEvent>
#include <QKeyEvent>
#include <QFocusEvent>
#include <QMessageBox>
#include <QOpenGLContext>
#include <QLabel>
#include <QEnterEvent>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QUrl>
#include <QFileInfo>

#include <windows.h>
#include <vulkan/vulkan_win32.h>
#include <Heron/Platform/Vulkan/VulkanContext.h>
#include <Heron/Platform/Vulkan/VulkanShader.h>
#include <Heron/Core/Log.h>
#include <Heron/Core/Input.h>
#include <Heron/Renderer/EditorCamera.h>
#include <Heron/Renderer/Texture.h>
#include <Heron/Audio/AudioSystem.h>
#include <Heron/UI/UISystem.h>
#include <Heron/Scripting/LuaScriptEngine.h>
#include <cmath>
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/matrix_decompose.hpp>
#include <Heron/Renderer/TerrainGenerator.h>

#define TINYOBJLOADER_IMPLEMENTATION
#include <tiny_obj_loader.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

QLabel* g_ScoreLabel = nullptr;

ViewportWidget::ViewportWidget(QWidget* parent)
    : QOpenGLWidget(parent)
{
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);
    setAcceptDrops(true);

    m_ActiveScene = Heron::CreateRef<Heron::Scene>();

    m_ScoreLabel = new QLabel("Score: 0", this);
    m_ScoreLabel->setStyleSheet(
        "QLabel { color: #F9FAFB; font-family: 'Segoe UI'; font-size: 18px; font-weight: 600; "
        "background-color: rgba(18, 20, 25, 210); border: 1px solid #2E3440; "
        "padding: 8px 14px; border-radius: 6px; min-width: 140px; }"
    );
    m_ScoreLabel->move(20, 20);
    m_ScoreLabel->hide();
    g_ScoreLabel = m_ScoreLabel;

    connect(&m_Timer, &QTimer::timeout, this, &ViewportWidget::updateGameLoop);
    m_FrameTimer.start();
    m_Timer.start(16);
}

ViewportWidget::~ViewportWidget()
{
}

void ViewportWidget::SetScene(Heron::Ref<Heron::Scene> scene)
{
    m_SelectedEntity = {};
    m_ActiveScene = scene;
    m_EditorScene = scene;
    emit SceneChanged(scene.get());
}

static HMODULE s_OpenGL32Module = nullptr;
static void* __stdcall QtGLGetProcAddress(const char* name) {
    void* p = nullptr;
    if (QOpenGLContext::currentContext()) {
        p = (void*)QOpenGLContext::currentContext()->getProcAddress(name);
    }
    if (!p) {
        if (!s_OpenGL32Module) {
            s_OpenGL32Module = LoadLibraryA("opengl32.dll");
        }
        if (s_OpenGL32Module) {
            p = (void*)GetProcAddress(s_OpenGL32Module, name);
        }
    }
    return p;
}

// ============================================================
//  MESH SHADER — simple solid color with MVP transform
// ============================================================
void ViewportWidget::CreateMeshShader()
{
    std::string vertSrc = R"(
        #version 330 core
        layout(location = 0) in vec3 a_Position;
        layout(location = 1) in vec3 a_Normal;
        layout(location = 2) in vec2 a_TexCoord;

        uniform mat4 u_ViewProjection;
        uniform mat4 u_Model;
        uniform mat4 u_LightSpaceMatrix;

        out vec3 v_Normal;
        out vec3 v_WorldPos;
        out vec2 v_TexCoord;
        out vec4 v_LightSpacePos;

        void main() {
            vec4 worldPos = u_Model * vec4(a_Position, 1.0);
            v_WorldPos = worldPos.xyz;
            v_Normal = mat3(transpose(inverse(u_Model))) * a_Normal;
            v_TexCoord = a_TexCoord;
            v_LightSpacePos = u_LightSpaceMatrix * worldPos;
            gl_Position = u_ViewProjection * worldPos;
        }
    )";

    std::string fragSrc = R"(
        #version 330 core
        in vec3 v_Normal;
        in vec3 v_WorldPos;
        in vec2 v_TexCoord;
        in vec4 v_LightSpacePos;

        uniform vec4 u_Color;
        uniform float u_Metallic;
        uniform float u_Roughness;
        uniform vec3 u_EmissiveColor;
        uniform float u_EmissiveIntensity;
        uniform sampler2D u_Texture;
        uniform sampler2D u_ShadowMap;

        uniform vec3 u_CameraPos;
        uniform vec3 u_DirLightDir;
        uniform vec3 u_DirLightColor;
        uniform float u_DirLightIntensity;
        uniform int u_HasDirLight;
        uniform int u_ShadowsEnabled;

        uniform int u_PointLightCount;
        uniform vec3 u_PointLightPos[8];
        uniform vec3 u_PointLightColor[8];
        uniform float u_PointLightIntensity[8];
        uniform float u_PointLightRange[8];

        uniform vec3 u_AmbientColor;
        uniform float u_AmbientIntensity;
        uniform int u_FogEnabled;
        uniform vec3 u_FogColor;
        uniform float u_FogDensity;
        uniform float u_Exposure;

        layout(location = 0) out vec4 FragColor;

        const float PI = 3.14159265359;

        float DistributionGGX(vec3 N, vec3 H, float roughness) {
            float a = roughness * roughness;
            float a2 = a * a;
            float NdotH = max(dot(N, H), 0.0);
            float denom = (NdotH * NdotH * (a2 - 1.0) + 1.0);
            return a2 / max(PI * denom * denom, 0.0001);
        }

        float GeometrySchlickGGX(float NdotV, float roughness) {
            float r = roughness + 1.0;
            float k = (r * r) / 8.0;
            return NdotV / max(NdotV * (1.0 - k) + k, 0.0001);
        }

        float GeometrySmith(vec3 N, vec3 V, vec3 L, float roughness) {
            return GeometrySchlickGGX(max(dot(N, V), 0.0), roughness)
                 * GeometrySchlickGGX(max(dot(N, L), 0.0), roughness);
        }

        vec3 FresnelSchlick(float cosTheta, vec3 F0) {
            return F0 + (1.0 - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
        }

        vec3 EvalLightPBR(vec3 N, vec3 V, vec3 L, vec3 radiance, vec3 albedo, float metallic, float roughness, vec3 F0) {
            vec3 H = normalize(L + V);
            float NDF = DistributionGGX(N, H, roughness);
            float G = GeometrySmith(N, V, L, roughness);
            vec3 F = FresnelSchlick(max(dot(H, V), 0.0), F0);

            float NdotL = max(dot(N, L), 0.0);
            float NdotV = max(dot(N, V), 0.0);
            vec3 specular = (NDF * G * F) / max(4.0 * NdotV * NdotL, 0.001);
            vec3 kD = (vec3(1.0) - F) * (1.0 - metallic);
            return (kD * albedo / PI + specular) * radiance * NdotL;
        }

        float ComputeShadow(vec4 lightSpacePos, vec3 normal, vec3 lightDir) {
            if (u_ShadowsEnabled == 0) return 1.0;
            vec3 proj = lightSpacePos.xyz / lightSpacePos.w;
            proj = proj * 0.5 + 0.5;
            if (proj.z > 1.0 || proj.x < 0.0 || proj.x > 1.0 || proj.y < 0.0 || proj.y > 1.0)
                return 1.0;

            float bias = max(0.0035 * (1.0 - max(dot(normal, lightDir), 0.0)), 0.0006);
            vec2 texelSize = 1.0 / textureSize(u_ShadowMap, 0);
            float shadow = 0.0;
            for (int x = -1; x <= 1; ++x) {
                for (int y = -1; y <= 1; ++y) {
                    float pcfDepth = texture(u_ShadowMap, proj.xy + vec2(x, y) * texelSize).r;
                    shadow += (proj.z - bias > pcfDepth) ? 0.0 : 1.0;
                }
            }
            return shadow / 9.0;
        }

        vec3 ACESFilm(vec3 x) {
            return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);
        }

        void main() {
            vec3 N = normalize(v_Normal);
            vec3 V = normalize(u_CameraPos - v_WorldPos);
            vec4 texColor = texture(u_Texture, v_TexCoord);
            if (texColor.a < 0.35) discard;
            vec3 albedo = texColor.rgb * u_Color.rgb;
            float metallic = clamp(u_Metallic, 0.0, 1.0);
            float roughness = clamp(u_Roughness, 0.05, 1.0);
            vec3 F0 = mix(vec3(0.04), albedo, metallic);

            vec3 hemiAmbient = mix(u_AmbientColor * 0.65, u_AmbientColor * 1.15, N.y * 0.5 + 0.5) * u_AmbientIntensity;
            vec3 lit = albedo * (1.0 - metallic * 0.75) * hemiAmbient;

            if (u_HasDirLight != 0) {
                vec3 L = normalize(-u_DirLightDir);
                float shadow = ComputeShadow(v_LightSpacePos, N, L);
                vec3 radiance = u_DirLightColor * u_DirLightIntensity * PI;
                lit += EvalLightPBR(N, V, L, radiance, albedo, metallic, roughness, F0) * shadow;
            } else {
                vec3 L = normalize(vec3(0.4, 0.85, 0.35));
                lit += EvalLightPBR(N, V, L, vec3(2.0), albedo, metallic, roughness, F0);
            }

            for (int i = 0; i < u_PointLightCount; ++i) {
                vec3 toLight = u_PointLightPos[i] - v_WorldPos;
                float dist = length(toLight);
                float range = max(u_PointLightRange[i], 0.001);
                if (dist < range) {
                    vec3 L = toLight / max(dist, 0.0001);
                    float rangeFalloff = clamp(1.0 - (dist / range) * (dist / range), 0.0, 1.0);
                    float atten = (rangeFalloff * rangeFalloff) / (1.0 + 0.09 * dist + 0.032 * dist * dist);
                    vec3 radiance = u_PointLightColor[i] * u_PointLightIntensity[i] * atten * PI;
                    lit += EvalLightPBR(N, V, L, radiance, albedo, metallic, roughness, F0);
                }
            }

            lit += u_EmissiveColor * max(u_EmissiveIntensity, 0.0);

            vec3 finalColor = ACESFilm(lit * max(u_Exposure, 0.01));
            if (u_FogEnabled != 0) {
                float viewDist = length(u_CameraPos - v_WorldPos);
                float fogFactor = exp(-pow(viewDist * u_FogDensity, 2.0));
                finalColor = mix(u_FogColor, finalColor, clamp(fogFactor, 0.0, 1.0));
            }
            FragColor = vec4(finalColor, texColor.a * u_Color.a);
        }
    )";

	if (Heron::RendererAPI::GetAPI() == Heron::RendererAPI::API::Vulkan) {
		m_MeshShader = Heron::Shader::Create("assets/shaders/Mesh.vert.spv", "assets/shaders/Mesh.frag.spv");
	} else {
		m_MeshShader = Heron::Shader::Create(vertSrc, fragSrc);
	}
}

void ViewportWidget::CreateTerrainShader()
{
    if (Heron::RendererAPI::GetAPI() == Heron::RendererAPI::API::Vulkan) return;

    std::string vertSrc = R"(
        #version 330 core
        layout(location = 0) in vec3 a_Position;
        layout(location = 1) in vec3 a_Normal;
        layout(location = 2) in vec2 a_TexCoord;

        uniform mat4 u_ViewProjection;
        uniform mat4 u_Model;
        uniform mat4 u_LightSpaceMatrix;
        uniform float u_TerrainSize;

        out vec3 v_Normal;
        out vec3 v_WorldPos;
        out vec2 v_TexCoord;
        out vec2 v_SplatUV;
        out vec4 v_LightSpacePos;

        void main() {
            vec4 worldPos = u_Model * vec4(a_Position, 1.0);
            v_WorldPos = worldPos.xyz;
            v_Normal = mat3(transpose(inverse(u_Model))) * a_Normal;
            v_TexCoord = a_TexCoord;
            v_SplatUV = clamp(a_Position.xz / max(u_TerrainSize, 0.001), 0.0, 1.0);
            v_LightSpacePos = u_LightSpaceMatrix * worldPos;
            gl_Position = u_ViewProjection * worldPos;
        }
    )";

    std::string fragSrc = R"(
        #version 330 core
        in vec3 v_Normal;
        in vec3 v_WorldPos;
        in vec2 v_TexCoord;
        in vec2 v_SplatUV;
        in vec4 v_LightSpacePos;

        uniform sampler2D u_Splatmap;
        uniform sampler2D u_Layer0;
        uniform sampler2D u_Layer1;
        uniform sampler2D u_Layer2;
        uniform sampler2D u_Layer3;
        uniform sampler2D u_ShadowMap;

        uniform int u_HasLayerTex0;
        uniform int u_HasLayerTex1;
        uniform int u_HasLayerTex2;
        uniform int u_HasLayerTex3;

        uniform vec3 u_CameraPos;
        uniform vec3 u_DirLightDir;
        uniform vec3 u_DirLightColor;
        uniform float u_DirLightIntensity;
        uniform int u_HasDirLight;
        uniform int u_ShadowsEnabled;

        uniform int u_PointLightCount;
        uniform vec3 u_PointLightPos[8];
        uniform vec3 u_PointLightColor[8];
        uniform float u_PointLightIntensity[8];
        uniform float u_PointLightRange[8];

        uniform vec3 u_AmbientColor;
        uniform float u_AmbientIntensity;
        uniform int u_FogEnabled;
        uniform vec3 u_FogColor;
        uniform float u_FogDensity;
        uniform float u_Exposure;

        layout(location = 0) out vec4 FragColor;

        float hash21(vec2 p) {
            p = fract(p * vec2(123.34, 456.21));
            p += dot(p, p + 45.32);
            return fract(p.x * p.y);
        }

        float ComputeShadow(vec4 lightSpacePos, vec3 normal, vec3 lightDir) {
            if (u_ShadowsEnabled == 0) return 1.0;
            vec3 proj = lightSpacePos.xyz / lightSpacePos.w;
            proj = proj * 0.5 + 0.5;
            if (proj.z > 1.0 || proj.x < 0.0 || proj.x > 1.0 || proj.y < 0.0 || proj.y > 1.0)
                return 1.0;

            float bias = max(0.004 * (1.0 - max(dot(normal, lightDir), 0.0)), 0.0008);
            vec2 texelSize = 1.0 / textureSize(u_ShadowMap, 0);
            float shadow = 0.0;
            for (int x = -1; x <= 1; ++x) {
                for (int y = -1; y <= 1; ++y) {
                    float pcfDepth = texture(u_ShadowMap, proj.xy + vec2(x, y) * texelSize).r;
                    shadow += (proj.z - bias > pcfDepth) ? 0.0 : 1.0;
                }
            }
            return shadow / 9.0;
        }

        vec3 ACESFilm(vec3 x) {
            return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);
        }

        void main() {
            vec4 splat = texture(u_Splatmap, v_SplatUV);
            float wSum = splat.r + splat.g + splat.b + splat.a;
            if (wSum > 0.001) splat /= wSum;
            else splat = vec4(1.0, 0.0, 0.0, 0.0);

            float micro = (hash21(floor(v_TexCoord * 8.0)) - 0.5) * 0.06;

            vec3 c0 = (u_HasLayerTex0 != 0) ? texture(u_Layer0, v_TexCoord).rgb : (vec3(0.24, 0.44, 0.21) + micro);
            vec3 c1 = (u_HasLayerTex1 != 0) ? texture(u_Layer1, v_TexCoord).rgb : (vec3(0.43, 0.31, 0.20) + micro);
            vec3 c2 = (u_HasLayerTex2 != 0) ? texture(u_Layer2, v_TexCoord).rgb : (vec3(0.36, 0.38, 0.42) + micro);
            vec3 c3 = (u_HasLayerTex3 != 0) ? texture(u_Layer3, v_TexCoord).rgb : (vec3(0.78, 0.74, 0.61) + micro);

            vec3 albedo = c0 * splat.r + c1 * splat.g + c2 * splat.b + c3 * splat.a;

            vec3 N = normalize(v_Normal);
            vec3 hemiAmbient = mix(u_AmbientColor * 0.65, u_AmbientColor * 1.15, N.y * 0.5 + 0.5) * u_AmbientIntensity;
            vec3 lit = albedo * hemiAmbient;

            if (u_HasDirLight != 0) {
                vec3 L = normalize(-u_DirLightDir);
                float diff = max(dot(N, L), 0.0);
                float shadow = ComputeShadow(v_LightSpacePos, N, L);
                lit += albedo * diff * u_DirLightColor * u_DirLightIntensity * shadow;
            } else {
                vec3 L = normalize(vec3(0.4, 0.85, 0.35));
                float diff = max(dot(N, L), 0.0);
                lit += albedo * (0.65 * diff);
            }

            for (int i = 0; i < u_PointLightCount; ++i) {
                vec3 toLight = u_PointLightPos[i] - v_WorldPos;
                float dist = length(toLight);
                float range = max(u_PointLightRange[i], 0.001);
                if (dist < range) {
                    vec3 L = toLight / max(dist, 0.0001);
                    float rangeFalloff = clamp(1.0 - (dist / range) * (dist / range), 0.0, 1.0);
                    float atten = (rangeFalloff * rangeFalloff) / (1.0 + 0.09 * dist + 0.032 * dist * dist);
                    float diff = max(dot(N, L), 0.0);
                    lit += albedo * diff * u_PointLightColor[i] * u_PointLightIntensity[i] * atten;
                }
            }

            vec3 finalColor = ACESFilm(lit * max(u_Exposure, 0.01));
            if (u_FogEnabled != 0) {
                float viewDist = length(u_CameraPos - v_WorldPos);
                float fogFactor = exp(-pow(viewDist * u_FogDensity, 2.0));
                finalColor = mix(u_FogColor, finalColor, clamp(fogFactor, 0.0, 1.0));
            }
            FragColor = vec4(finalColor, 1.0);
        }
    )";

    m_TerrainShader = Heron::Shader::Create(vertSrc, fragSrc);
}

void ViewportWidget::CreateGrassShader()
{
    if (Heron::RendererAPI::GetAPI() == Heron::RendererAPI::API::Vulkan) return;

    std::string vertSrc = R"(
        #version 330 core
        layout(location = 0) in vec3 a_Position;
        layout(location = 1) in vec3 a_Normal;
        layout(location = 2) in vec2 a_TexCoord;

        uniform mat4 u_ViewProjection;
        uniform mat4 u_Model;
        uniform float u_Time;

        out vec2 v_TexCoord;
        out float v_Tint;
        out vec3 v_WorldPos;

        void main() {
            vec4 worldPos = u_Model * vec4(a_Position, 1.0);
            float sway = sin(u_Time * 2.2 + worldPos.x * 0.7 + worldPos.z * 0.5) * 0.14 * a_TexCoord.y;
            worldPos.x += sway;
            worldPos.z += sway * 0.5;
            v_TexCoord = a_TexCoord;
            v_Tint = a_Normal.x;
            v_WorldPos = worldPos.xyz;
            gl_Position = u_ViewProjection * worldPos;
        }
    )";

    std::string fragSrc = R"(
        #version 330 core
        in vec2 v_TexCoord;
        in float v_Tint;
        in vec3 v_WorldPos;

        uniform sampler2D u_GrassTex;
        uniform int u_HasGrassTex;
        uniform vec3 u_CameraPos;
        uniform int u_FogEnabled;
        uniform vec3 u_FogColor;
        uniform float u_FogDensity;
        uniform float u_Exposure;
        uniform vec3 u_AmbientColor;
        uniform float u_AmbientIntensity;

        layout(location = 0) out vec4 FragColor;

        void main() {
            vec3 col;
            if (u_HasGrassTex != 0) {
                vec4 tex = texture(u_GrassTex, v_TexCoord);
                if (tex.a < 0.35) discard;
                col = tex.rgb * v_Tint;
            } else {
                float x = v_TexCoord.x;
                float y = v_TexCoord.y;
                float blade1 = 1.0 - smoothstep(0.0, (1.0 - y) * 0.18 + 0.01, abs(x - 0.25));
                float blade2 = 1.0 - smoothstep(0.0, (1.0 - y) * 0.20 + 0.01, abs(x - 0.52));
                float blade3 = 1.0 - smoothstep(0.0, (1.0 - y) * 0.17 + 0.01, abs(x - 0.78));
                float alpha = max(blade1, max(blade2, blade3));
                if (alpha < 0.35) discard;

                vec3 rootCol = vec3(0.16, 0.34, 0.13);
                vec3 tipCol  = vec3(0.42, 0.66, 0.24);
                col = mix(rootCol, tipCol, y) * v_Tint;
            }
            col *= (0.75 + u_AmbientColor * u_AmbientIntensity);
            col = clamp(col * max(u_Exposure, 0.01), 0.0, 1.0);
            if (u_FogEnabled != 0) {
                float viewDist = length(u_CameraPos - v_WorldPos);
                float fogFactor = exp(-pow(viewDist * u_FogDensity, 2.0));
                col = mix(u_FogColor, col, clamp(fogFactor, 0.0, 1.0));
            }
            FragColor = vec4(col, 1.0);
        }
    )";

    m_GrassShader = Heron::Shader::Create(vertSrc, fragSrc);
}

void ViewportWidget::CreateShadowResources()
{
    if (Heron::RendererAPI::GetAPI() == Heron::RendererAPI::API::Vulkan) return;

    std::string shadowVert = R"(
        #version 330 core
        layout(location = 0) in vec3 a_Position;
        uniform mat4 u_LightSpaceMatrix;
        uniform mat4 u_Model;
        void main() {
            gl_Position = u_LightSpaceMatrix * u_Model * vec4(a_Position, 1.0);
        }
    )";
    std::string shadowFrag = R"(
        #version 330 core
        void main() {}
    )";
    m_ShadowShader = Heron::Shader::Create(shadowVert, shadowFrag);

    constexpr int kShadowSize = 2048;
    glGenFramebuffers(1, &m_ShadowFBO);
    glGenTextures(1, &m_ShadowDepthTex);
    glBindTexture(GL_TEXTURE_2D, m_ShadowDepthTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, kShadowSize, kShadowSize, 0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    float borderColor[] = { 1.0f, 1.0f, 1.0f, 1.0f };
    glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, borderColor);

    glBindFramebuffer(GL_FRAMEBUFFER, m_ShadowFBO);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, m_ShadowDepthTex, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    glBindFramebuffer(GL_FRAMEBUFFER, defaultFramebufferObject());
}

void ViewportWidget::CreateParticleResources()
{
    if (Heron::RendererAPI::GetAPI() == Heron::RendererAPI::API::Vulkan) return;

    std::string vertSrc = R"(
        #version 330 core
        layout(location = 0) in vec3 a_Position;
        layout(location = 1) in vec2 a_TexCoord;

        uniform mat4 u_ViewProjection;
        uniform vec3 u_Center;
        uniform float u_Size;
        uniform vec3 u_CamRight;
        uniform vec3 u_CamUp;

        out vec2 v_TexCoord;
        out vec3 v_WorldPos;

        void main() {
            vec3 worldPos = u_Center
                          + u_CamRight * (a_Position.x * u_Size)
                          + u_CamUp    * (a_Position.y * u_Size);
            v_TexCoord = a_TexCoord;
            v_WorldPos = worldPos;
            gl_Position = u_ViewProjection * vec4(worldPos, 1.0);
        }
    )";

    std::string fragSrc = R"(
        #version 330 core
        in vec2 v_TexCoord;
        in vec3 v_WorldPos;

        uniform vec4 u_Color;
        uniform vec3 u_CameraPos;
        uniform int u_FogEnabled;
        uniform vec3 u_FogColor;
        uniform float u_FogDensity;

        layout(location = 0) out vec4 FragColor;

        void main() {
            float d = length(v_TexCoord * 2.0 - 1.0);
            float mask = smoothstep(1.0, 0.12, d);
            if (mask <= 0.01) discard;

            vec3 col = u_Color.rgb;
            if (u_FogEnabled != 0) {
                float viewDist = length(u_CameraPos - v_WorldPos);
                float fogFactor = exp(-pow(viewDist * u_FogDensity, 2.0));
                col = mix(u_FogColor, col, clamp(fogFactor, 0.0, 1.0));
            }
            FragColor = vec4(col, u_Color.a * mask);
        }
    )";

    m_ParticleShader = Heron::Shader::Create(vertSrc, fragSrc);

    m_ParticleQuadVAO = Heron::VertexArray::Create();
    float quadVerts[] = {
        -0.5f, -0.5f, 0.0f,  0.0f, 0.0f,
         0.5f, -0.5f, 0.0f,  1.0f, 0.0f,
         0.5f,  0.5f, 0.0f,  1.0f, 1.0f,
        -0.5f,  0.5f, 0.0f,  0.0f, 1.0f
    };
    uint32_t quadIdx[] = { 0, 1, 2, 2, 3, 0 };
    auto qVBO = Heron::VertexBuffer::Create(quadVerts, sizeof(quadVerts));
    qVBO->SetLayout({
        { Heron::ShaderDataType::Float3, "a_Position" },
        { Heron::ShaderDataType::Float2, "a_TexCoord" }
    });
    m_ParticleQuadVAO->AddVertexBuffer(qVBO);
    m_ParticleQuadVAO->SetIndexBuffer(Heron::IndexBuffer::Create(quadIdx, 6));
}

void ViewportWidget::RenderParticles(const glm::mat4& viewProj, const glm::vec3& camRight, const glm::vec3& camUp,
                                     const glm::vec3& camPos, bool fogEnabled, const glm::vec3& fogColor, float fogDensity)
{
    if (!m_ActiveScene || !m_ParticleShader || !m_ParticleQuadVAO) return;
    if (Heron::RendererAPI::GetAPI() == Heron::RendererAPI::API::Vulkan) return;

    auto view = m_ActiveScene->GetRegistry().view<Heron::ParticleEmitterComponent>();
    bool anyParticles = false;
    for (auto e : view) {
        if (!view.get<Heron::ParticleEmitterComponent>(e).Particles.empty()) {
            anyParticles = true;
            break;
        }
    }
    if (!anyParticles) return;

    glEnable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glDepthMask(GL_FALSE);

    m_ParticleShader->Bind();
    m_ParticleShader->SetMat4("u_ViewProjection", viewProj);
    m_ParticleShader->SetFloat3("u_CamRight", camRight);
    m_ParticleShader->SetFloat3("u_CamUp", camUp);
    m_ParticleShader->SetFloat3("u_CameraPos", camPos);
    m_ParticleShader->SetInt("u_FogEnabled", fogEnabled ? 1 : 0);
    m_ParticleShader->SetFloat3("u_FogColor", fogColor);
    m_ParticleShader->SetFloat("u_FogDensity", fogDensity);
    m_ParticleQuadVAO->Bind();

    for (auto e : view) {
        const auto& pe = view.get<Heron::ParticleEmitterComponent>(e);
        if (pe.Particles.empty()) continue;

        if (pe.Additive) {
            glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        } else {
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        }

        for (const auto& p : pe.Particles) {
            float t = 1.0f - (p.LifeRemaining / std::max(0.001f, p.Lifetime));
            t = std::clamp(t, 0.0f, 1.0f);
            float size = glm::mix(pe.StartSize, pe.EndSize, t);
            if (size <= 0.001f) continue;

            glm::vec4 col(
                glm::mix(pe.StartColor[0], pe.EndColor[0], t),
                glm::mix(pe.StartColor[1], pe.EndColor[1], t),
                glm::mix(pe.StartColor[2], pe.EndColor[2], t),
                glm::mix(pe.StartColor[3], pe.EndColor[3], t)
            );
            m_ParticleShader->SetFloat3("u_Center", glm::vec3(p.Position[0], p.Position[1], p.Position[2]));
            m_ParticleShader->SetFloat("u_Size", size);
            m_ParticleShader->SetFloat4("u_Color", col);
            Heron::RenderCommand::DrawIndexed(m_ParticleQuadVAO);
        }
    }

    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_TRUE);
    glEnable(GL_CULL_FACE);
}

Heron::Ref<Heron::VertexArray> ViewportWidget::ResolveMeshVAO(const Heron::MeshComponent& mesh)
{
    Heron::Ref<Heron::VertexArray> vaoToBind;
    if (mesh.Type == Heron::PrimitiveType::Custom && !mesh.ModelPath.empty()) {
        if (m_CustomMeshes.find(mesh.ModelPath) == m_CustomMeshes.end()) {
            m_CustomMeshes[mesh.ModelPath] = LoadCustomMesh(mesh.ModelPath);
        }
        vaoToBind = m_CustomMeshes[mesh.ModelPath];
    } else {
        auto it = m_PrimitiveMeshes.find((int)mesh.Type);
        if (it != m_PrimitiveMeshes.end()) vaoToBind = it->second;
    }
    if (!vaoToBind) vaoToBind = m_PrimitiveMeshes[(int)Heron::PrimitiveType::Cube];
    return vaoToBind;
}

void ViewportWidget::RenderShadowPass(const glm::mat4& lightSpaceMatrix)
{
    if (!m_ActiveScene || !m_ShadowFBO || !m_ShadowShader) return;
    if (Heron::RendererAPI::GetAPI() == Heron::RendererAPI::API::Vulkan) return;

    GLint prevVp[4] = { 0, 0, 1, 1 };
    glGetIntegerv(GL_VIEWPORT, prevVp);

    glBindFramebuffer(GL_FRAMEBUFFER, m_ShadowFBO);
    glViewport(0, 0, 2048, 2048);
    glClear(GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glCullFace(GL_FRONT);

    m_ShadowShader->Bind();
    m_ShadowShader->SetMat4("u_LightSpaceMatrix", lightSpaceMatrix);

    auto& registry = m_ActiveScene->GetRegistry();
    auto meshView = registry.view<Heron::TransformComponent, Heron::MeshComponent>();
    for (auto entity : meshView) {
        auto& mesh = meshView.get<Heron::MeshComponent>(entity);
        if (!mesh.CastShadows || mesh.Type == Heron::PrimitiveType::None) continue;
        auto vao = ResolveMeshVAO(mesh);
        if (!vao) continue;
        Heron::Entity e{ entity, m_ActiveScene.get() };
        m_ShadowShader->SetMat4("u_Model", e.GetWorldTransform());
        if (mesh.DoubleSided || mesh.Type == Heron::PrimitiveType::Custom) glDisable(GL_CULL_FACE);
        else { glEnable(GL_CULL_FACE); glCullFace(GL_FRONT); }
        vao->Bind();
        Heron::RenderCommand::DrawIndexed(vao);
    }

    glDisable(GL_CULL_FACE);
    auto terrainView = registry.view<Heron::TransformComponent, Heron::TerrainComponent>();
    for (auto entity : terrainView) {
        auto& terrain = terrainView.get<Heron::TerrainComponent>(entity);
        if (!terrain.Mesh) terrain.Mesh = Heron::TerrainGenerator::GenerateTerrain(terrain);
        if (!terrain.Mesh) continue;
        Heron::Entity e{ entity, m_ActiveScene.get() };
        m_ShadowShader->SetMat4("u_Model", e.GetWorldTransform());
        terrain.Mesh->Bind();
        Heron::RenderCommand::DrawIndexed(terrain.Mesh);
    }

    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glBindFramebuffer(GL_FRAMEBUFFER, defaultFramebufferObject());
    glViewport(prevVp[0], prevVp[1], prevVp[2], prevVp[3]);
}

void ViewportWidget::CreateSkyboxShader()
{
    std::string vertSrc = R"(
        #version 410 core
        layout (location = 0) in vec3 a_Position;

        out vec3 v_TexCoords;

        uniform mat4 u_Projection;
        uniform mat4 u_View;

        void main() {
            v_TexCoords = a_Position;
            vec4 pos = u_Projection * u_View * vec4(a_Position, 1.0);
            gl_Position = pos.xyww; // Force z to w, so it renders at depth = 1.0
        }
    )";

    std::string fragSrc = R"(
        #version 410 core
        out vec4 FragColor;

        in vec3 v_TexCoords;
        uniform samplerCube u_Skybox;

        void main() {
            FragColor = texture(u_Skybox, v_TexCoords);
        }
    )";

	if (Heron::RendererAPI::GetAPI() == Heron::RendererAPI::API::Vulkan) {
		m_SkyboxShader = Heron::Shader::Create("assets/shaders/Skybox.vert.spv", "assets/shaders/Skybox.frag.spv");
	} else {
		m_SkyboxShader = Heron::Shader::Create(vertSrc, fragSrc);
	}
}

// ============================================================
//  PRIMITIVE MESH GENERATION — Cube, Plane, Cylinder
// ============================================================
void ViewportWidget::GeneratePrimitiveMeshes()
{
    // ---- CUBE (24 vertices with normals & UVs for flat shading) ----
    {
        float s = 0.5f;
        // pos(3) + normal(3) + uv(2) = 8 floats per vertex, 6 faces * 4 verts = 24 verts
        float cubeVerts[] = {
            // Front face (+Z)
            -s,-s, s,  0, 0, 1, 0,0,   s,-s, s,  0, 0, 1, 1,0,   s, s, s,  0, 0, 1, 1,1,  -s, s, s,  0, 0, 1, 0,1,
            // Back face (-Z)
             s,-s,-s,  0, 0,-1, 0,0,  -s,-s,-s,  0, 0,-1, 1,0,  -s, s,-s,  0, 0,-1, 1,1,   s, s,-s,  0, 0,-1, 0,1,
            // Top face (+Y)
            -s, s, s,  0, 1, 0, 0,0,   s, s, s,  0, 1, 0, 1,0,   s, s,-s,  0, 1, 0, 1,1,  -s, s,-s,  0, 1, 0, 0,1,
            // Bottom face (-Y)
            -s,-s,-s,  0,-1, 0, 0,0,   s,-s,-s,  0,-1, 0, 1,0,   s,-s, s,  0,-1, 0, 1,1,  -s,-s, s,  0,-1, 0, 0,1,
            // Right face (+X)
             s,-s, s,  1, 0, 0, 0,0,   s,-s,-s,  1, 0, 0, 1,0,   s, s,-s,  1, 0, 0, 1,1,   s, s, s,  1, 0, 0, 0,1,
            // Left face (-X)
            -s,-s,-s, -1, 0, 0, 0,0,  -s,-s, s, -1, 0, 0, 1,0,  -s, s, s, -1, 0, 0, 1,1,  -s, s,-s, -1, 0, 0, 0,1,
        };
        uint32_t cubeIdx[] = {
             0, 1, 2, 2, 3, 0,   // Front
             4, 5, 6, 6, 7, 4,   // Back
             8, 9,10,10,11, 8,   // Top
            12,13,14,14,15,12,   // Bottom
            16,17,18,18,19,16,   // Right
            20,21,22,22,23,20,   // Left
        };

        auto vao = Heron::VertexArray::Create();
        auto vbo = Heron::VertexBuffer::Create(cubeVerts, sizeof(cubeVerts));
        vbo->SetLayout({
            { Heron::ShaderDataType::Float3, "a_Position" },
            { Heron::ShaderDataType::Float3, "a_Normal" },
            { Heron::ShaderDataType::Float2, "a_TexCoord" }
        });
        vao->AddVertexBuffer(vbo);
        auto ibo = Heron::IndexBuffer::Create(cubeIdx, 36);
        vao->SetIndexBuffer(ibo);

        m_PrimitiveMeshes[(int)Heron::PrimitiveType::Cube] = vao;
    }

    // ---- PLANE (4 vertices, slightly above 0 to avoid being hidden by the grid) ----
    {
        float planeVerts[] = {
            // pos + normal + uv
            -5.0f, 0.001f, -5.0f,  0, 1, 0,  0.0f, 0.0f,
             5.0f, 0.001f, -5.0f,  0, 1, 0,  1.0f, 0.0f,
             5.0f, 0.001f,  5.0f,  0, 1, 0,  1.0f, 1.0f,
            -5.0f, 0.001f,  5.0f,  0, 1, 0,  0.0f, 1.0f,
        };
        uint32_t planeIdx[] = { 0, 1, 2, 2, 3, 0 };

        auto vao = Heron::VertexArray::Create();
        auto vbo = Heron::VertexBuffer::Create(planeVerts, sizeof(planeVerts));
        vbo->SetLayout({
            { Heron::ShaderDataType::Float3, "a_Position" },
            { Heron::ShaderDataType::Float3, "a_Normal" },
            { Heron::ShaderDataType::Float2, "a_TexCoord" }
        });
        vao->AddVertexBuffer(vbo);
        auto ibo = Heron::IndexBuffer::Create(planeIdx, 6);
        vao->SetIndexBuffer(ibo);

        m_PrimitiveMeshes[(int)Heron::PrimitiveType::Plane] = vao;
    }

    // ---- CYLINDER (generated procedurally) ----
    {
        const int segments = 24;
        const float radius = 0.5f;
        const float height = 1.0f;
        const float halfH = height / 2.0f;

        // We need: top ring, bottom ring, top cap center, bottom cap center
        // Side faces: segments * 2 verts (top + bottom rings)
        // Cap faces: segments verts + 1 center each
        std::vector<float> verts;
        std::vector<uint32_t> indices;

        // --- Side vertices ---
        for (int i = 0; i <= segments; i++) {
            float angle = (float)i / segments * 2.0f * (float)M_PI;
            float nx = cosf(angle);
            float nz = sinf(angle);
            float x = radius * nx;
            float z = radius * nz;
            float u = (float)i / segments;

            // Top vertex
            verts.insert(verts.end(), { x, halfH, z, nx, 0, nz, u, 1.0f });
            // Bottom vertex
            verts.insert(verts.end(), { x, -halfH, z, nx, 0, nz, u, 0.0f });
        }

        // Side indices
        for (int i = 0; i < segments; i++) {
            uint32_t top1 = i * 2;
            uint32_t bot1 = i * 2 + 1;
            uint32_t top2 = (i + 1) * 2;
            uint32_t bot2 = (i + 1) * 2 + 1;
            indices.insert(indices.end(), { top1, bot1, top2, top2, bot1, bot2 });
        }

        // --- Top cap ---
        uint32_t topCenter = (uint32_t)(verts.size() / 8);
        verts.insert(verts.end(), { 0, halfH, 0, 0, 1, 0, 0.5f, 0.5f }); // center
        for (int i = 0; i <= segments; i++) {
            float angle = (float)i / segments * 2.0f * (float)M_PI;
            float x = radius * cosf(angle);
            float z = radius * sinf(angle);
            float u = 0.5f + 0.5f * cosf(angle);
            float v = 0.5f + 0.5f * sinf(angle);
            verts.insert(verts.end(), { x, halfH, z, 0, 1, 0, u, v });
        }
        for (int i = 0; i < segments; i++) {
            indices.insert(indices.end(), { topCenter, topCenter + 1 + (uint32_t)i, topCenter + 2 + (uint32_t)i });
        }

        // --- Bottom cap ---
        uint32_t botCenter = (uint32_t)(verts.size() / 8);
        verts.insert(verts.end(), { 0, -halfH, 0, 0, -1, 0, 0.5f, 0.5f }); // center
        for (int i = 0; i <= segments; i++) {
            float angle = (float)i / segments * 2.0f * (float)M_PI;
            float x = radius * cosf(angle);
            float z = radius * sinf(angle);
            float u = 0.5f + 0.5f * cosf(angle);
            float v = 0.5f - 0.5f * sinf(angle);
            verts.insert(verts.end(), { x, -halfH, z, 0, -1, 0, u, v });
        }
        for (int i = 0; i < segments; i++) {
            indices.insert(indices.end(), { botCenter, botCenter + 2 + (uint32_t)i, botCenter + 1 + (uint32_t)i });
        }

        auto vao = Heron::VertexArray::Create();
        auto vbo = Heron::VertexBuffer::Create(verts.data(), (uint32_t)(verts.size() * sizeof(float)));
        vbo->SetLayout({
            { Heron::ShaderDataType::Float3, "a_Position" },
            { Heron::ShaderDataType::Float3, "a_Normal" },
            { Heron::ShaderDataType::Float2, "a_TexCoord" }
        });
        vao->AddVertexBuffer(vbo);
        auto ibo = Heron::IndexBuffer::Create(indices.data(), (uint32_t)indices.size());
        vao->SetIndexBuffer(ibo);

        m_PrimitiveMeshes[(int)Heron::PrimitiveType::Cylinder] = vao;
    }

    // ---- SPHERE (UV Sphere, generated procedurally) ----
    {
        const int stacks = 18;
        const int sectors = 24;
        const float radius = 0.5f;

        std::vector<float> verts;
        std::vector<uint32_t> indices;

        for (int i = 0; i <= stacks; ++i) {
            float v = (float)i / (float)stacks;
            float phi = v * (float)M_PI;
            float sinPhi = sinf(phi);
            float cosPhi = cosf(phi);

            for (int j = 0; j <= sectors; ++j) {
                float u = (float)j / (float)sectors;
                float theta = u * 2.0f * (float)M_PI;
                float nx = sinPhi * cosf(theta);
                float ny = cosPhi;
                float nz = sinPhi * sinf(theta);

                verts.insert(verts.end(), {
                    radius * nx, radius * ny, radius * nz,
                    nx, ny, nz,
                    u, 1.0f - v
                });
            }
        }

        for (int i = 0; i < stacks; ++i) {
            for (int j = 0; j < sectors; ++j) {
                uint32_t first = (uint32_t)(i * (sectors + 1) + j);
                uint32_t second = first + (uint32_t)(sectors + 1);
                indices.insert(indices.end(), { first, second, first + 1, first + 1, second, second + 1 });
            }
        }

        auto vao = Heron::VertexArray::Create();
        auto vbo = Heron::VertexBuffer::Create(verts.data(), (uint32_t)(verts.size() * sizeof(float)));
        vbo->SetLayout({
            { Heron::ShaderDataType::Float3, "a_Position" },
            { Heron::ShaderDataType::Float3, "a_Normal" },
            { Heron::ShaderDataType::Float2, "a_TexCoord" }
        });
        vao->AddVertexBuffer(vbo);
        auto ibo = Heron::IndexBuffer::Create(indices.data(), (uint32_t)indices.size());
        vao->SetIndexBuffer(ibo);

        m_PrimitiveMeshes[(int)Heron::PrimitiveType::Sphere] = vao;
    }
}

Heron::Ref<Heron::VertexArray> ViewportWidget::LoadCustomMesh(const std::string& path)
{
    if (path.empty()) return nullptr;

    tinyobj::ObjReaderConfig reader_config;
    reader_config.mtl_search_path = "./";
    tinyobj::ObjReader reader;

    if (!reader.ParseFromFile(path, reader_config)) {
        if (!reader.Error().empty()) {
            HRN_CORE_ERROR("TinyObjReader: {0}", reader.Error());
        }
        return nullptr;
    }

    if (!reader.Warning().empty()) {
        HRN_CORE_WARN("TinyObjReader: {0}", reader.Warning());
    }

    auto& attrib = reader.GetAttrib();
    auto& shapes = reader.GetShapes();

    std::vector<float> vertices;
    std::vector<uint32_t> indices;

    uint32_t indexOffset = 0;
    for (size_t s = 0; s < shapes.size(); s++) {
        size_t index_offset = 0;
        for (size_t f = 0; f < shapes[s].mesh.num_face_vertices.size(); f++) {
            size_t fv = size_t(shapes[s].mesh.num_face_vertices[f]);

            for (size_t v = 0; v < fv; v++) {
                tinyobj::index_t idx = shapes[s].mesh.indices[index_offset + v];

                tinyobj::real_t vx = attrib.vertices[3 * size_t(idx.vertex_index) + 0];
                tinyobj::real_t vy = attrib.vertices[3 * size_t(idx.vertex_index) + 1];
                tinyobj::real_t vz = attrib.vertices[3 * size_t(idx.vertex_index) + 2];
                vertices.push_back(vx);
                vertices.push_back(vy);
                vertices.push_back(vz);

                if (idx.normal_index >= 0) {
                    tinyobj::real_t nx = attrib.normals[3 * size_t(idx.normal_index) + 0];
                    tinyobj::real_t ny = attrib.normals[3 * size_t(idx.normal_index) + 1];
                    tinyobj::real_t nz = attrib.normals[3 * size_t(idx.normal_index) + 2];
                    vertices.push_back(nx);
                    vertices.push_back(ny);
                    vertices.push_back(nz);
                } else {
                    vertices.push_back(0.0f);
                    vertices.push_back(1.0f);
                    vertices.push_back(0.0f);
                }

                if (idx.texcoord_index >= 0) {
                    tinyobj::real_t tx = attrib.texcoords[2 * size_t(idx.texcoord_index) + 0];
                    tinyobj::real_t ty = attrib.texcoords[2 * size_t(idx.texcoord_index) + 1];
                    vertices.push_back(tx);
                    vertices.push_back(ty);
                } else {
                    vertices.push_back(0.0f);
                    vertices.push_back(0.0f);
                }

                indices.push_back(indexOffset++);
            }
            index_offset += fv;
        }
    }

    auto vao = Heron::VertexArray::Create();
    auto vbo = Heron::VertexBuffer::Create(vertices.data(), (uint32_t)(vertices.size() * sizeof(float)));
    vbo->SetLayout({
        { Heron::ShaderDataType::Float3, "a_Position" },
        { Heron::ShaderDataType::Float3, "a_Normal" },
        { Heron::ShaderDataType::Float2, "a_TexCoord" }
    });
    vao->AddVertexBuffer(vbo);
    
    auto ibo = Heron::IndexBuffer::Create(indices.data(), (uint32_t)indices.size());
    vao->SetIndexBuffer(ibo);

    return vao;
}

// ============================================================
//  INIT GL
// ============================================================
void ViewportWidget::initializeGL()
{
	if (Heron::RendererAPI::GetAPI() == Heron::RendererAPI::API::Vulkan) {
        Heron::RenderCommand::Init();
		// Initialize Vulkan surface using HWND
		HWND hwnd = (HWND)this->winId();
		VkWin32SurfaceCreateInfoKHR createInfo{};
		createInfo.sType = VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR;
		createInfo.hwnd = hwnd;
		createInfo.hinstance = GetModuleHandle(nullptr);

		if (vkCreateWin32SurfaceKHR(Heron::VulkanContext::Get()->GetInstance(), &createInfo, nullptr, &m_VulkanSurface) != VK_SUCCESS) {
			HRN_CORE_ERROR("Failed to create Vulkan Win32 Surface!");
		}

		m_VulkanSwapchain = std::make_shared<Heron::VulkanSwapchain>(m_VulkanSurface, width(), height());
	} else {
		int status = gladLoadGL((GLADloadfunc)QtGLGetProcAddress);
		if (!status) {
			HRN_CORE_ERROR("Failed to initialize GLAD inside QOpenGLWidget!");
		} else {
			HRN_CORE_INFO("GLAD initialized in Qt Viewport. Version: {0}.{1}", GLAD_VERSION_MAJOR(status), GLAD_VERSION_MINOR(status));
		}
		
        HRN_CORE_INFO("initializeGL: Calling RenderCommand::Init()...");
        Heron::RenderCommand::Init();
        HRN_CORE_INFO("initializeGL: RenderCommand::Init() done.");
	}

    HRN_CORE_INFO("initializeGL: Creating WhiteTexture...");
    uint32_t whiteTextureData = 0xffffffff;
    m_WhiteTexture = Heron::Texture2D::Create(1, 1);
    m_WhiteTexture->SetData(&whiteTextureData, sizeof(uint32_t));
    m_WhiteTexture->Bind();
    HRN_CORE_INFO("initializeGL: WhiteTexture created and bound.");

    // ===== Grid Setup =====
    HRN_CORE_INFO("initializeGL: Setting up Grid VAO...");
    m_GridVAO = Heron::VertexArray::Create();
    float quadVerts[4 * 3] = {
        -1.0f, -1.0f, 0.0f,
         1.0f, -1.0f, 0.0f,
         1.0f,  1.0f, 0.0f,
        -1.0f,  1.0f, 0.0f
    };
    auto vbo = Heron::VertexBuffer::Create(quadVerts, sizeof(quadVerts));
    vbo->SetLayout({ { Heron::ShaderDataType::Float3, "a_Position" } });
    m_GridVAO->AddVertexBuffer(vbo);
    uint32_t quadIdx[6] = { 0, 1, 2, 2, 3, 0 };
    auto ibo = Heron::IndexBuffer::Create(quadIdx, 6);
    m_GridVAO->SetIndexBuffer(ibo);

    // ===== Gizmo Setup =====
    if (Heron::RendererAPI::GetAPI() == Heron::RendererAPI::API::Vulkan) {
        m_GizmoShader = Heron::Shader::Create("assets/shaders/Gizmo.vert.spv", "assets/shaders/Gizmo.frag.spv");
    } else {
        std::string gizmoVert = R"(
            #version 330 core
            layout(location = 0) in vec3 a_Position;
            uniform mat4 u_ViewProjection;
            uniform mat4 u_Model;
            void main() {
                gl_Position = u_ViewProjection * u_Model * vec4(a_Position, 1.0);
            }
        )";
        std::string gizmoFrag = R"(
            #version 330 core
            uniform vec4 u_Color;
            layout(location = 0) out vec4 FragColor;
            void main() {
                FragColor = u_Color;
            }
        )";
        m_GizmoShader = Heron::Shader::Create(gizmoVert, gizmoFrag);
    }

    m_GizmoLineVAO = Heron::VertexArray::Create();
    float lineVerts[] = { 0.0f, 0.0f, 0.0f,  1.0f, 0.0f, 0.0f };
    auto lineVBO = Heron::VertexBuffer::Create(lineVerts, sizeof(lineVerts));
    lineVBO->SetLayout({ { Heron::ShaderDataType::Float3, "a_Position" } });
    m_GizmoLineVAO->AddVertexBuffer(lineVBO);
    uint32_t lineIdx[] = { 0, 1 };
    m_GizmoLineVAO->SetIndexBuffer(Heron::IndexBuffer::Create(lineIdx, 2));

    m_GizmoCircleVAO = Heron::VertexArray::Create();
    const int numSegments = 64;
    std::vector<float> circleVerts;
    std::vector<uint32_t> circleIdx;
    for (int i = 0; i < numSegments; i++) {
        float theta = 2.0f * 3.1415926f * float(i) / float(numSegments);
        circleVerts.push_back(cosf(theta));
        circleVerts.push_back(sinf(theta));
        circleVerts.push_back(0.0f);
        
        // Generate LINE_LIST indices
        circleIdx.push_back(i);
        circleIdx.push_back((i + 1) % numSegments);
    }
    auto circleVBO = Heron::VertexBuffer::Create(circleVerts.data(), circleVerts.size() * sizeof(float));
    circleVBO->SetLayout({ { Heron::ShaderDataType::Float3, "a_Position" } });
    m_GizmoCircleVAO->AddVertexBuffer(circleVBO);
    m_GizmoCircleVAO->SetIndexBuffer(Heron::IndexBuffer::Create(circleIdx.data(), circleIdx.size()));

    // Solid 3D Cone pointing along +X (from x=0 to x=1, radius=0.36) for Move Arrowheads
    {
        m_GizmoConeVAO = Heron::VertexArray::Create();
        const int coneSegs = 16;
        const float coneR = 0.36f;
        std::vector<float> coneVerts;
        std::vector<uint32_t> coneIdx;
        coneVerts.insert(coneVerts.end(), { 1.0f, 0.0f, 0.0f }); // 0: tip
        coneVerts.insert(coneVerts.end(), { 0.0f, 0.0f, 0.0f }); // 1: base center
        for (int i = 0; i < coneSegs; ++i) {
            float a = 2.0f * (float)M_PI * (float)i / (float)coneSegs;
            coneVerts.insert(coneVerts.end(), { 0.0f, coneR * cosf(a), coneR * sinf(a) });
        }
        for (int i = 0; i < coneSegs; ++i) {
            uint32_t cur = 2 + (uint32_t)i;
            uint32_t nxt = 2 + (uint32_t)((i + 1) % coneSegs);
            coneIdx.insert(coneIdx.end(), { 0, cur, nxt });
            coneIdx.insert(coneIdx.end(), { 1, nxt, cur });
        }
        auto coneVBO = Heron::VertexBuffer::Create(coneVerts.data(), (uint32_t)(coneVerts.size() * sizeof(float)));
        coneVBO->SetLayout({ { Heron::ShaderDataType::Float3, "a_Position" } });
        m_GizmoConeVAO->AddVertexBuffer(coneVBO);
        m_GizmoConeVAO->SetIndexBuffer(Heron::IndexBuffer::Create(coneIdx.data(), (uint32_t)coneIdx.size()));
    }

    // Solid Unit Cube ([-0.5, 0.5]^3) for Scale Handles & Center Anchor
    {
        m_GizmoCubeVAO = Heron::VertexArray::Create();
        float cVerts[] = {
            -0.5f,-0.5f,-0.5f,  0.5f,-0.5f,-0.5f,  0.5f, 0.5f,-0.5f, -0.5f, 0.5f,-0.5f,
            -0.5f,-0.5f, 0.5f,  0.5f,-0.5f, 0.5f,  0.5f, 0.5f, 0.5f, -0.5f, 0.5f, 0.5f
        };
        uint32_t cIdx[] = {
            0,1,2, 2,3,0,  4,5,6, 6,7,4,
            0,4,7, 7,3,0,  1,5,6, 6,2,1,
            3,2,6, 6,7,3,  0,1,5, 5,4,0
        };
        auto cubeVBO = Heron::VertexBuffer::Create(cVerts, sizeof(cVerts));
        cubeVBO->SetLayout({ { Heron::ShaderDataType::Float3, "a_Position" } });
        m_GizmoCubeVAO->AddVertexBuffer(cubeVBO);
        m_GizmoCubeVAO->SetIndexBuffer(Heron::IndexBuffer::Create(cIdx, 36));
    }

    // Wireframe Unit Box ([-1, 1]^3) for Collider Debug Rendering
    {
        m_ColliderBoxVAO = Heron::VertexArray::Create();
        float wireVerts[] = {
            -1.0f,-1.0f,-1.0f,  1.0f,-1.0f,-1.0f,  1.0f, 1.0f,-1.0f, -1.0f, 1.0f,-1.0f,
            -1.0f,-1.0f, 1.0f,  1.0f,-1.0f, 1.0f,  1.0f, 1.0f, 1.0f, -1.0f, 1.0f, 1.0f
        };
        uint32_t wireIdx[] = {
            0,1, 1,2, 2,3, 3,0,
            4,5, 5,6, 6,7, 7,4,
            0,4, 1,5, 2,6, 3,7
        };
        auto wireVBO = Heron::VertexBuffer::Create(wireVerts, sizeof(wireVerts));
        wireVBO->SetLayout({ { Heron::ShaderDataType::Float3, "a_Position" } });
        m_ColliderBoxVAO->AddVertexBuffer(wireVBO);
        m_ColliderBoxVAO->SetIndexBuffer(Heron::IndexBuffer::Create(wireIdx, 24));
    }

    // ===== Skybox Setup =====
    CreateSkyboxShader();
    m_SkyboxVAO = Heron::VertexArray::Create();
    float skyboxVerts[] = {
        // positions          
        -1.0f,  1.0f, -1.0f,
        -1.0f, -1.0f, -1.0f,
         1.0f, -1.0f, -1.0f,
         1.0f,  1.0f, -1.0f,
        -1.0f, -1.0f,  1.0f,
        -1.0f,  1.0f,  1.0f,
         1.0f, -1.0f,  1.0f,
         1.0f,  1.0f,  1.0f,
    };
    uint32_t skyboxIdx[] = {
        0, 1, 2, 2, 3, 0, // front
        4, 5, 7, 7, 6, 4, // back
        5, 0, 3, 3, 7, 5, // top
        1, 4, 6, 6, 2, 1, // bottom
        5, 4, 1, 1, 0, 5, // left
        3, 2, 6, 6, 7, 3  // right
    };
    auto skyboxVBO = Heron::VertexBuffer::Create(skyboxVerts, sizeof(skyboxVerts));
    skyboxVBO->SetLayout({ { Heron::ShaderDataType::Float3, "a_Position" } });
    m_SkyboxVAO->AddVertexBuffer(skyboxVBO);
    m_SkyboxVAO->SetIndexBuffer(Heron::IndexBuffer::Create(skyboxIdx, 36));

    // Grid shader (infinite grid via ray-plane intersection)
    std::string gridVert = R"(
        #version 330 core
        layout(location = 0) in vec3 a_Position;
        uniform mat4 u_InvView;
        uniform mat4 u_InvProj;
        out vec3 v_NearPoint;
        out vec3 v_FarPoint;

        vec3 UnprojectPoint(float x, float y, float z) {
            vec4 clipPoint = vec4(x, y, z, 1.0);
            vec4 viewPoint = u_InvProj * clipPoint;
            viewPoint = viewPoint / viewPoint.w;
            vec4 worldPoint = u_InvView * viewPoint;
            return worldPoint.xyz / worldPoint.w;
        }

        void main() {
            v_NearPoint = UnprojectPoint(a_Position.x, a_Position.y, 0.0);
            v_FarPoint  = UnprojectPoint(a_Position.x, a_Position.y, 1.0);
            gl_Position = vec4(a_Position, 1.0);
        }
    )";

    std::string gridFrag = R"(
        #version 330 core
        in vec3 v_NearPoint;
        in vec3 v_FarPoint;
        uniform mat4 u_View;
        uniform mat4 u_Proj;
        uniform float u_Near;
        uniform float u_Far;
        layout(location = 0) out vec4 FragColor;

        float ComputeDepth(vec3 pos) {
            vec4 clipPos = u_Proj * u_View * vec4(pos, 1.0);
            return (clipPos.z / clipPos.w) * 0.5 + 0.5;
        }

        float ComputeLinearDepth(vec3 pos) {
            vec4 clipPos = u_Proj * u_View * vec4(pos, 1.0);
            float clipDepth = (clipPos.z / clipPos.w) * 2.0 - 1.0;
            float linearDepth = (2.0 * u_Near * u_Far) / (u_Far + u_Near - clipDepth * (u_Far - u_Near));
            return linearDepth / u_Far;
        }

        vec4 Grid(vec3 fragPos3D, float scale) {
            vec2 coord = fragPos3D.xz * scale;
            vec2 derivative = fwidth(coord);
            vec2 grid = abs(fract(coord - 0.5) - 0.5) / derivative;
            float line = min(grid.x, grid.y);
            float minimumx = min(derivative.x, 1.0);
            float minimumz = min(derivative.y, 1.0);
            vec4 color = vec4(0.3, 0.3, 0.3, 1.0 - min(line, 1.0));
            if (fragPos3D.x > -0.1 * minimumx && fragPos3D.x < 0.1 * minimumx)
                color.xyz = vec3(0.8, 0.2, 0.2);
            if (fragPos3D.z > -0.1 * minimumz && fragPos3D.z < 0.1 * minimumz)
                color.xyz = vec3(0.2, 0.2, 0.8);
            return color;
        }

        void main() {
            float t = -v_NearPoint.y / (v_FarPoint.y - v_NearPoint.y);
            if (t < 0.0) discard;
            vec3 fragPos3D = v_NearPoint + t * (v_FarPoint - v_NearPoint);
            gl_FragDepth = ComputeDepth(fragPos3D);
            float linearDepth = ComputeLinearDepth(fragPos3D);
            float fade = max(0.0, 0.5 - linearDepth);
            FragColor = Grid(fragPos3D, 1.0) + Grid(fragPos3D, 0.1);
            FragColor.a *= fade;
        }
    )";

	if (Heron::RendererAPI::GetAPI() == Heron::RendererAPI::API::Vulkan) {
		m_GridShader = Heron::Shader::Create("assets/shaders/Grid.vert.spv", "assets/shaders/Grid.frag.spv");
	} else {
		m_GridShader = Heron::Shader::Create(gridVert, gridFrag);
	}

    // ===== Mesh Shader + Primitives =====
    CreateMeshShader();
    CreateTerrainShader();
    CreateGrassShader();
    CreateShadowResources();
    CreateParticleResources();
    GeneratePrimitiveMeshes();
}

struct SceneLightingData {
    glm::vec3 CameraPos{ 0.0f, 2.0f, 10.0f };
    bool HasDirLight = false;
    glm::vec3 DirLightDir{ 0.4f, -0.8f, -0.35f };
    glm::vec3 DirLightColor{ 1.0f, 0.98f, 0.94f };
    float DirLightIntensity = 1.0f;
    bool CastShadows = false;
    glm::mat4 LightSpaceMatrix{ 1.0f };

    int PointLightCount = 0;
    glm::vec3 PointLightPos[8]{};
    glm::vec3 PointLightColor[8]{};
    float PointLightIntensity[8]{};
    float PointLightRange[8]{};

    glm::vec3 AmbientColor{ 0.28f, 0.34f, 0.44f };
    float AmbientIntensity = 0.35f;
    bool FogEnabled = false;
    glm::vec3 FogColor{ 0.52f, 0.64f, 0.78f };
    float FogDensity = 0.012f;
    float Exposure = 1.0f;
};

static SceneLightingData GatherSceneLighting(Heron::Scene* scene, const glm::vec3& camPos, const glm::vec3& camFwd)
{
    SceneLightingData out;
    out.CameraPos = camPos;
    if (!scene) return out;

    auto& registry = scene->GetRegistry();

    auto envView = registry.view<Heron::EnvironmentComponent>();
    for (auto e : envView) {
        const auto& env = envView.get<Heron::EnvironmentComponent>(e);
        out.AmbientColor = { env.AmbientColor[0], env.AmbientColor[1], env.AmbientColor[2] };
        out.AmbientIntensity = env.AmbientIntensity;
        out.FogEnabled = env.FogEnabled;
        out.FogColor = { env.FogColor[0], env.FogColor[1], env.FogColor[2] };
        out.FogDensity = env.FogDensity;
        out.Exposure = env.Exposure;
        break;
    }

    auto lightView = registry.view<Heron::TransformComponent, Heron::LightComponent>();
    for (auto entity : lightView) {
        auto [tr, light] = lightView.get<Heron::TransformComponent, Heron::LightComponent>(entity);
        if (light.Type == Heron::LightType::Directional) {
            if (!out.HasDirLight) {
                glm::mat4 rotMat = glm::rotate(glm::mat4(1.0f), tr.Rotation[0], glm::vec3(1, 0, 0))
                                 * glm::rotate(glm::mat4(1.0f), tr.Rotation[1], glm::vec3(0, 1, 0))
                                 * glm::rotate(glm::mat4(1.0f), tr.Rotation[2], glm::vec3(0, 0, 1));
                out.DirLightDir = glm::normalize(glm::vec3(rotMat * glm::vec4(0.0f, 0.0f, -1.0f, 0.0f)));
                out.DirLightColor = { light.Color[0], light.Color[1], light.Color[2] };
                out.DirLightIntensity = light.Intensity;
                out.HasDirLight = true;
                out.CastShadows = light.CastShadows;

                if (out.CastShadows) {
                    glm::vec3 focus = camPos + camFwd * 18.0f;
                    focus.y = 0.0f;
                    glm::vec3 up = (std::abs(out.DirLightDir.y) > 0.98f) ? glm::vec3(0, 0, 1) : glm::vec3(0, 1, 0);
                    glm::vec3 lightPos = focus - out.DirLightDir * 85.0f;
                    glm::mat4 lightViewMat = glm::lookAt(lightPos, focus, up);
                    // Texel-snap shadow frustum in light space to prevent shadow shimmer during movement
                    constexpr float shadowExtent = 110.0f;
                    constexpr float worldUnitsPerTexel = shadowExtent / 2048.0f;
                    glm::vec4 focusLS = lightViewMat * glm::vec4(focus, 1.0f);
                    focusLS.x = std::floor(focusLS.x / worldUnitsPerTexel) * worldUnitsPerTexel;
                    focusLS.y = std::floor(focusLS.y / worldUnitsPerTexel) * worldUnitsPerTexel;
                    glm::vec3 snappedFocus = glm::vec3(glm::inverse(lightViewMat) * focusLS);
                    lightViewMat = glm::lookAt(snappedFocus - out.DirLightDir * 85.0f, snappedFocus, up);
                    glm::mat4 lightProjMat = glm::ortho(-55.0f, 55.0f, -55.0f, 55.0f, 1.0f, 200.0f);
                    out.LightSpaceMatrix = lightProjMat * lightViewMat;
                }
            }
        } else if (light.Type == Heron::LightType::Point && out.PointLightCount < 8) {
            Heron::Entity le{ entity, scene };
            glm::mat4 world = le.GetWorldTransform();
            int idx = out.PointLightCount++;
            out.PointLightPos[idx] = glm::vec3(world[3]);
            out.PointLightColor[idx] = { light.Color[0], light.Color[1], light.Color[2] };
            out.PointLightIntensity[idx] = light.Intensity;
            out.PointLightRange[idx] = light.Range;
        }
    }

    return out;
}

static void ApplyLightingUniforms(const Heron::Ref<Heron::Shader>& shader, const SceneLightingData& data, uint32_t shadowTex, bool fullLights)
{
    shader->SetFloat3("u_CameraPos", data.CameraPos);
    shader->SetFloat3("u_AmbientColor", data.AmbientColor);
    shader->SetFloat("u_AmbientIntensity", data.AmbientIntensity);
    shader->SetInt("u_FogEnabled", data.FogEnabled ? 1 : 0);
    shader->SetFloat3("u_FogColor", data.FogColor);
    shader->SetFloat("u_FogDensity", data.FogDensity);
    shader->SetFloat("u_Exposure", data.Exposure);

    if (!fullLights) return;

    shader->SetMat4("u_LightSpaceMatrix", data.LightSpaceMatrix);
    shader->SetInt("u_HasDirLight", data.HasDirLight ? 1 : 0);
    shader->SetFloat3("u_DirLightDir", data.DirLightDir);
    shader->SetFloat3("u_DirLightColor", data.DirLightColor);
    shader->SetFloat("u_DirLightIntensity", data.DirLightIntensity);
    shader->SetInt("u_ShadowsEnabled", (data.HasDirLight && data.CastShadows && shadowTex != 0) ? 1 : 0);

    glActiveTexture(GL_TEXTURE6);
    glBindTexture(GL_TEXTURE_2D, shadowTex);
    shader->SetInt("u_ShadowMap", 6);
    glActiveTexture(GL_TEXTURE0);

    shader->SetInt("u_PointLightCount", data.PointLightCount);
    for (int i = 0; i < data.PointLightCount; ++i) {
        std::string idx = std::to_string(i);
        shader->SetFloat3("u_PointLightPos[" + idx + "]", data.PointLightPos[i]);
        shader->SetFloat3("u_PointLightColor[" + idx + "]", data.PointLightColor[i]);
        shader->SetFloat("u_PointLightIntensity[" + idx + "]", data.PointLightIntensity[i]);
        shader->SetFloat("u_PointLightRange[" + idx + "]", data.PointLightRange[i]);
    }
}

// ============================================================
//  RENDER ENTITIES
// ============================================================
void ViewportWidget::RenderEntities()
{
    if (!m_ActiveScene) return;

    glm::mat4 viewProj = m_Camera.GetViewProjection();
    glm::vec3 camPos = m_Camera.GetPosition();
    glm::vec3 camFwd = m_Camera.GetForwardDirection();

    if (m_ViewMode == ViewMode::Game) {
        auto cameraView = m_ActiveScene->GetRegistry().view<Heron::TransformComponent, Heron::CameraComponent>();
        for (auto entity : cameraView) {
            auto [transform, camera] = cameraView.get<Heron::TransformComponent, Heron::CameraComponent>(entity);
            if (camera.Primary) {
                float aspect = (height() > 0) ? ((float)width() / (float)height()) : 1.0f;

                glm::mat4 projection = glm::perspective(glm::radians(camera.FOV), aspect, camera.NearClip, camera.FarClip);
                if (Heron::RendererAPI::GetAPI() == Heron::RendererAPI::API::Vulkan) {
                    projection[2][2] = projection[2][2] * 0.5f + projection[2][3] * 0.5f;
                    projection[3][2] = projection[3][2] * 0.5f + projection[3][3] * 0.5f;
                }

                Heron::Entity camEntity = { entity, m_ActiveScene.get() };
                glm::mat4 model = camEntity.GetWorldTransform();

                glm::vec3 scale, translation, skew;
                glm::quat rotation;
                glm::vec4 perspective;
                glm::decompose(model, scale, rotation, translation, skew, perspective);

                glm::mat4 cleanModel = glm::translate(glm::mat4(1.0f), translation) * glm::mat4_cast(rotation);
                glm::mat4 view = glm::inverse(cleanModel);

                camPos = translation;
                camFwd = rotation * glm::vec3(0.0f, 0.0f, -1.0f);
                viewProj = projection * view;
                break;
            }
        }
    }

    if (Heron::RendererAPI::GetAPI() == Heron::RendererAPI::API::Vulkan) {
        if (m_VulkanSwapchain && m_PrimitiveMeshes.count((int)Heron::PrimitiveType::Cube)) {
            auto vkShader = std::static_pointer_cast<Heron::VulkanShader>(m_MeshShader);
            auto pass = m_VulkanSwapchain->GetRenderPass();
            auto layout = m_PrimitiveMeshes[(int)Heron::PrimitiveType::Cube]->GetVertexBuffers()[0]->GetLayout();
            vkShader->BuildPipeline(pass, layout, true, false);
        }
    }

    SceneLightingData lighting = GatherSceneLighting(m_ActiveScene.get(), camPos, camFwd);

    m_MeshShader->Bind();
    m_MeshShader->SetMat4("u_ViewProjection", viewProj);

    if (Heron::RendererAPI::GetAPI() != Heron::RendererAPI::API::Vulkan) {
        ApplyLightingUniforms(m_MeshShader, lighting, m_ShadowDepthTex, true);
    } else {
        Heron::VulkanShader::SceneData sceneData{};
        sceneData.ViewProjection = viewProj;
        sceneData.HasLight = lighting.HasDirLight ? 1 : 0;
        if (lighting.HasDirLight) {
            sceneData.LightDir = glm::vec4(lighting.DirLightDir, 0.0f);
            sceneData.LightColor = glm::vec4(lighting.DirLightColor, 0.0f);
            sceneData.LightIntensity = lighting.DirLightIntensity;
        }
        if (m_MeshShader) std::static_pointer_cast<Heron::VulkanShader>(m_MeshShader)->SetSceneData(sceneData);
        if (m_GizmoShader) std::static_pointer_cast<Heron::VulkanShader>(m_GizmoShader)->SetSceneData(sceneData);
        if (m_GridShader) std::static_pointer_cast<Heron::VulkanShader>(m_GridShader)->SetSceneData(sceneData);
    }

    auto& registry = m_ActiveScene->GetRegistry();
    auto view = registry.view<Heron::TransformComponent, Heron::MeshComponent>();
    const bool isVulkanApi = (Heron::RendererAPI::GetAPI() == Heron::RendererAPI::API::Vulkan);

    // Extract 6 view-projection frustum planes for conservative mesh culling
    glm::vec4 frustumPlanes[6];
    auto normalizePlane = [](const glm::vec4& p) {
        float l = glm::length(glm::vec3(p));
        return (l > 1e-6f) ? (p / l) : p;
    };
    frustumPlanes[0] = normalizePlane(glm::vec4(viewProj[0][3] + viewProj[0][0], viewProj[1][3] + viewProj[1][0], viewProj[2][3] + viewProj[2][0], viewProj[3][3] + viewProj[3][0]));
    frustumPlanes[1] = normalizePlane(glm::vec4(viewProj[0][3] - viewProj[0][0], viewProj[1][3] - viewProj[1][0], viewProj[2][3] - viewProj[2][0], viewProj[3][3] - viewProj[3][0]));
    frustumPlanes[2] = normalizePlane(glm::vec4(viewProj[0][3] + viewProj[0][1], viewProj[1][3] + viewProj[1][1], viewProj[2][3] + viewProj[2][1], viewProj[3][3] + viewProj[3][1]));
    frustumPlanes[3] = normalizePlane(glm::vec4(viewProj[0][3] - viewProj[0][1], viewProj[1][3] - viewProj[1][1], viewProj[2][3] - viewProj[2][1], viewProj[3][3] - viewProj[3][1]));
    frustumPlanes[4] = normalizePlane(glm::vec4(viewProj[0][3] + viewProj[0][2], viewProj[1][3] + viewProj[1][2], viewProj[2][3] + viewProj[2][2], viewProj[3][3] + viewProj[3][2]));
    frustumPlanes[5] = normalizePlane(glm::vec4(viewProj[0][3] - viewProj[0][2], viewProj[1][3] - viewProj[1][2], viewProj[2][3] - viewProj[2][2], viewProj[3][3] - viewProj[3][2]));

    struct DrawItem {
        entt::entity entity;
        glm::mat4 model;
        float distSq;
    };
    std::vector<DrawItem> opaqueItems;
    std::vector<DrawItem> transparentItems;

    for (auto entity : view) {
        auto& mesh = view.get<Heron::MeshComponent>(entity);
        if (mesh.Type == Heron::PrimitiveType::None || mesh.Color[3] <= 0.005f) continue;

        Heron::Entity e{ entity, m_ActiveScene.get() };
        glm::mat4 model = e.GetWorldTransform();
        glm::vec3 worldPos(model[3]);

        float sx = glm::length(glm::vec3(model[0]));
        float sy = glm::length(glm::vec3(model[1]));
        float sz = glm::length(glm::vec3(model[2]));
        float maxScale = std::max({ sx, sy, sz, 0.01f });
        float baseR = (mesh.Type == Heron::PrimitiveType::Custom) ? 14.0f
                    : (mesh.Type == Heron::PrimitiveType::Plane ? 7.5f : 1.25f);
        float radius = baseR * maxScale;

        bool visible = true;
        for (int p = 0; p < 6; ++p) {
            if (glm::dot(glm::vec3(frustumPlanes[p]), worldPos) + frustumPlanes[p].w < -radius) {
                visible = false;
                break;
            }
        }
        if (!visible) continue;

        glm::vec3 d = worldPos - camPos;
        float distSq = glm::dot(d, d);
        if (mesh.Color[3] < 0.99f) {
            transparentItems.push_back({ entity, model, distSq });
        } else {
            opaqueItems.push_back({ entity, model, distSq });
        }
    }

    std::sort(transparentItems.begin(), transparentItems.end(),
              [](const DrawItem& a, const DrawItem& b) { return a.distSq > b.distSq; });

    auto drawMeshItem = [&](const DrawItem& item) {
        auto& mesh = view.get<Heron::MeshComponent>(item.entity);

        m_MeshShader->SetMat4("u_Model", item.model);
        m_MeshShader->SetFloat4("u_Color", glm::vec4(
            mesh.Color[0], mesh.Color[1], mesh.Color[2], mesh.Color[3]
        ));
        if (!isVulkanApi) {
            m_MeshShader->SetFloat("u_Metallic", mesh.Metallic);
            m_MeshShader->SetFloat("u_Roughness", mesh.Roughness);
            m_MeshShader->SetFloat3("u_EmissiveColor", glm::vec3(
                mesh.EmissiveColor[0], mesh.EmissiveColor[1], mesh.EmissiveColor[2]
            ));
            m_MeshShader->SetFloat("u_EmissiveIntensity", mesh.EmissiveIntensity);
        }

        Heron::Ref<Heron::VertexArray> vaoToBind = ResolveMeshVAO(mesh);

        if (isVulkanApi) {
            auto pass = m_VulkanSwapchain->GetRenderPass();
            auto vkShader = std::static_pointer_cast<Heron::VulkanShader>(m_MeshShader);
            vkShader->BuildPipeline(pass, vaoToBind->GetVertexBuffers()[0]->GetLayout(), true, false);
        }

        if (!mesh.Texture && !mesh.TexturePath.empty()) {
            auto texIt = m_MeshTextureCache.find(mesh.TexturePath);
            if (texIt != m_MeshTextureCache.end()) {
                mesh.Texture = texIt->second;
            } else {
                auto loaded = Heron::Texture2D::Create(mesh.TexturePath);
                m_MeshTextureCache[mesh.TexturePath] = loaded;
                mesh.Texture = loaded;
            }
        }

        if (mesh.Texture && mesh.Texture->GetWidth() > 0) {
            mesh.Texture->Bind(0);
        } else if (m_WhiteTexture) {
            m_WhiteTexture->Bind(0);
        }
        m_MeshShader->SetInt("u_Texture", 0);

        if (vaoToBind) {
            vaoToBind->Bind();
            bool twoSided = mesh.DoubleSided || (mesh.Type == Heron::PrimitiveType::Custom);
            if (isVulkanApi) {
                std::static_pointer_cast<Heron::VulkanShader>(m_MeshShader)->Bind();
            } else if (twoSided) {
                glDisable(GL_CULL_FACE);
            }
            Heron::RenderCommand::DrawIndexed(vaoToBind);
            if (!isVulkanApi && twoSided) {
                glEnable(GL_CULL_FACE);
            }
        }
    };

    for (const auto& item : opaqueItems) {
        drawMeshItem(item);
    }

    if (!transparentItems.empty()) {
        if (!isVulkanApi) glDepthMask(GL_FALSE);
        for (const auto& item : transparentItems) {
            drawMeshItem(item);
        }
        if (!isVulkanApi) glDepthMask(GL_TRUE);
    }
}

// ============================================================
//  RESIZE / PAINT
// ============================================================
void ViewportWidget::resizeGL(int w, int h)
{
    if (Heron::RendererAPI::GetAPI() == Heron::RendererAPI::API::Vulkan) {
        if (m_VulkanSwapchain) m_VulkanSwapchain->OnResize(w, h);
    } else {
        glViewport(0, 0, w, h);
    }
    m_Camera.OnResize(w, h);
}



void ViewportWidget::paintGL()
{
	bool isVulkan = Heron::RendererAPI::GetAPI() == Heron::RendererAPI::API::Vulkan;

	if (isVulkan) {
		if (m_VulkanSwapchain) {
			if (!m_VulkanSwapchain->BeginFrame()) return;
		} else {
			return;
		}
	} else {
		glm::vec3 activeCamPos = m_Camera.GetPosition();
		glm::vec3 activeCamFwd = m_Camera.GetForwardDirection();
		if (m_ViewMode == ViewMode::Game && m_ActiveScene) {
			auto cameraView = m_ActiveScene->GetRegistry().view<Heron::TransformComponent, Heron::CameraComponent>();
			for (auto camEnt : cameraView) {
				auto [camTr, camComp] = cameraView.get<Heron::TransformComponent, Heron::CameraComponent>(camEnt);
				if (camComp.Primary) {
					Heron::Entity ce{ camEnt, m_ActiveScene.get() };
					glm::vec3 sc, tr, sk; glm::quat rot; glm::vec4 persp;
					glm::decompose(ce.GetWorldTransform(), sc, rot, tr, sk, persp);
					activeCamPos = tr;
					activeCamFwd = rot * glm::vec3(0.0f, 0.0f, -1.0f);
					break;
				}
			}
		}

		SceneLightingData frameLighting = GatherSceneLighting(m_ActiveScene.get(), activeCamPos, activeCamFwd);
		if (frameLighting.HasDirLight && frameLighting.CastShadows) {
			RenderShadowPass(frameLighting.LightSpaceMatrix);
		}

		if (frameLighting.FogEnabled) {
			Heron::RenderCommand::SetClearColor(frameLighting.FogColor.r, frameLighting.FogColor.g, frameLighting.FogColor.b, 1.0f);
		} else {
			Heron::RenderCommand::SetClearColor(0.1f, 0.1f, 0.1f, 1.0f);
		}
		Heron::RenderCommand::Clear();
		glEnable(GL_BLEND);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		glEnable(GL_DEPTH_TEST);
	}

	// 0) Draw Skybox first (so transparent grid doesn't occlude it with depth writes)
	if (!isVulkan && m_ActiveScene) {
		auto skyboxView = m_ActiveScene->GetRegistry().view<Heron::SkyboxComponent>();
		for (auto entity : skyboxView) {
			auto& sc = skyboxView.get<Heron::SkyboxComponent>(entity);
			
			if (!sc.Texture) {
				bool hasAll = true;
				for (int i=0; i<6; i++) {
					if (sc.TexturePaths[i].empty()) hasAll = false;
				}
				if (hasAll) {
					std::vector<std::string> paths;
					for (int i=0; i<6; i++) paths.push_back(sc.TexturePaths[i]);
					sc.Texture = Heron::TextureCube::Create(paths);
				}
			}
			
			if (sc.Texture) {
				glDepthMask(GL_FALSE); // Don't write to depth buffer
				glDisable(GL_DEPTH_TEST); // Force draw over background

				m_SkyboxShader->Bind();
				
				glm::mat4 view = glm::mat4(1.0f);
				glm::mat4 projection = glm::mat4(1.0f);
				
				if (m_ViewMode == ViewMode::Game) {
					auto cameraView = m_ActiveScene->GetRegistry().view<Heron::TransformComponent, Heron::CameraComponent>();
					for (auto camEnt : cameraView) {
						auto [transform, camera] = cameraView.get<Heron::TransformComponent, Heron::CameraComponent>(camEnt);
						if (camera.Primary) {
							float aspect = (height() > 0) ? ((float)width() / (float)height()) : 1.0f;
							projection = glm::perspective(glm::radians(camera.FOV), aspect, camera.NearClip, camera.FarClip);
							
							Heron::Entity ce{ camEnt, m_ActiveScene.get() };
							glm::vec3 sc, tr, sk; glm::quat rot; glm::vec4 persp;
							glm::decompose(ce.GetWorldTransform(), sc, rot, tr, sk, persp);
							view = glm::inverse(glm::translate(glm::mat4(1.0f), tr) * glm::mat4_cast(rot));
							break;
						}
					}
				} else {
					projection = m_Camera.GetProjection();
					view = m_Camera.GetViewMatrix();
				}

				view = glm::mat4(glm::mat3(view));
				
				m_SkyboxShader->SetMat4("u_View", view);
				m_SkyboxShader->SetMat4("u_Projection", projection);
				
				sc.Texture->Bind(0);
				m_SkyboxShader->SetInt("u_Skybox", 0);
				
				m_SkyboxVAO->Bind();
				glDisable(GL_CULL_FACE);
				glDrawElements(GL_TRIANGLES, 36, GL_UNSIGNED_INT, 0);
				glEnable(GL_CULL_FACE);
				
				glEnable(GL_DEPTH_TEST);
				glDepthMask(GL_TRUE);
				break;
			}
		}
	}

	// 1) Draw all spawned mesh entities (Opaque)
	RenderEntities();

    // 1.5) Draw Terrain entities & Grass
    if (m_ActiveScene) {
        glm::mat4 terrainViewProj = m_Camera.GetViewProjection();
        glm::vec3 terrainCamPos = m_Camera.GetPosition();
        glm::vec3 terrainCamFwd = m_Camera.GetForwardDirection();
        if (m_ViewMode == ViewMode::Game) {
            auto cameraView = m_ActiveScene->GetRegistry().view<Heron::TransformComponent, Heron::CameraComponent>();
            for (auto camEnt : cameraView) {
                auto [camTr, camComp] = cameraView.get<Heron::TransformComponent, Heron::CameraComponent>(camEnt);
                if (camComp.Primary) {
                    float aspect = (height() > 0) ? ((float)width() / (float)height()) : 1.0f;
                    glm::mat4 proj = glm::perspective(glm::radians(camComp.FOV), aspect, camComp.NearClip, camComp.FarClip);
                    Heron::Entity ce{ camEnt, m_ActiveScene.get() };
                    glm::vec3 sc, tr, sk; glm::quat rot; glm::vec4 persp;
                    glm::decompose(ce.GetWorldTransform(), sc, rot, tr, sk, persp);
                    glm::mat4 view = glm::inverse(glm::translate(glm::mat4(1.0f), tr) * glm::mat4_cast(rot));
                    terrainCamPos = tr;
                    terrainCamFwd = rot * glm::vec3(0.0f, 0.0f, -1.0f);
                    terrainViewProj = proj * view;
                    break;
                }
            }
        }

        SceneLightingData terrainLighting = GatherSceneLighting(m_ActiveScene.get(), terrainCamPos, terrainCamFwd);

        auto terrainView = m_ActiveScene->GetRegistry().view<Heron::TransformComponent, Heron::TerrainComponent>();
        for (auto entity : terrainView) {
            auto& terrain = terrainView.get<Heron::TerrainComponent>(entity);

            if (!terrain.Mesh) {
                terrain.Mesh = Heron::TerrainGenerator::GenerateTerrain(terrain);
            }

            if (terrain.Mesh) {
                Heron::Entity e{ entity, m_ActiveScene.get() };
                glm::mat4 model = e.GetWorldTransform();

                if (!isVulkan && m_TerrainShader) {
                    Heron::TerrainGenerator::EnsureSplatmap(terrain);
                    if (!terrain.SplatmapTexture) {
                        terrain.SplatmapTexture = Heron::Texture2D::Create((uint32_t)terrain.SplatResolution, (uint32_t)terrain.SplatResolution);
                        terrain.SplatmapDirty = true;
                    }
                    if (terrain.SplatmapDirty && !terrain.SplatmapData.empty()) {
                        terrain.SplatmapTexture->SetData(terrain.SplatmapData.data(), (uint32_t)terrain.SplatmapData.size());
                        terrain.SplatmapDirty = false;
                    }

                    if (!terrain.LayerTextures[0] && terrain.LayerTexturePaths[0].empty() && !terrain.TexturePath.empty()) {
                        terrain.LayerTexturePaths[0] = terrain.TexturePath;
                    }
                    for (int l = 0; l < 4; ++l) {
                        if (!terrain.LayerTextures[l] && !terrain.LayerTexturePaths[l].empty()) {
                            terrain.LayerTextures[l] = Heron::Texture2D::Create(terrain.LayerTexturePaths[l]);
                        }
                    }

                    m_TerrainShader->Bind();
                    m_TerrainShader->SetMat4("u_ViewProjection", terrainViewProj);
                    m_TerrainShader->SetMat4("u_Model", model);
                    m_TerrainShader->SetFloat("u_TerrainSize", terrain.Size);
                    ApplyLightingUniforms(m_TerrainShader, terrainLighting, m_ShadowDepthTex, true);

                    terrain.SplatmapTexture->Bind(0);
                    m_TerrainShader->SetInt("u_Splatmap", 0);

                    const char* samplerNames[4] = { "u_Layer0", "u_Layer1", "u_Layer2", "u_Layer3" };
                    const char* hasNames[4] = { "u_HasLayerTex0", "u_HasLayerTex1", "u_HasLayerTex2", "u_HasLayerTex3" };
                    for (int l = 0; l < 4; ++l) {
                        if (terrain.LayerTextures[l] && terrain.LayerTextures[l]->GetWidth() > 0) {
                            terrain.LayerTextures[l]->Bind((uint32_t)(l + 1));
                            m_TerrainShader->SetInt(hasNames[l], 1);
                        } else {
                            if (m_WhiteTexture) m_WhiteTexture->Bind((uint32_t)(l + 1));
                            m_TerrainShader->SetInt(hasNames[l], 0);
                        }
                        m_TerrainShader->SetInt(samplerNames[l], l + 1);
                    }

                    terrain.Mesh->Bind();
                    Heron::RenderCommand::DrawIndexed(terrain.Mesh);

                    // Draw Grass Instances
                    if (terrain.GrassDirty || (!terrain.GrassInstances.empty() && !terrain.GrassMesh)) {
                        Heron::TerrainGenerator::BuildGrassMesh(terrain);
                    }
                    if (terrain.GrassMesh && m_GrassShader) {
                        if (!terrain.GrassTexture && !terrain.GrassTexturePath.empty()) {
                            terrain.GrassTexture = Heron::Texture2D::Create(terrain.GrassTexturePath);
                        }
                        m_GrassShader->Bind();
                        m_GrassShader->SetMat4("u_ViewProjection", terrainViewProj);
                        m_GrassShader->SetMat4("u_Model", model);
                        m_GrassShader->SetFloat("u_Time", m_ElapsedTime);
                        ApplyLightingUniforms(m_GrassShader, terrainLighting, 0, false);
                        if (terrain.GrassTexture) {
                            terrain.GrassTexture->Bind(0);
                            m_GrassShader->SetInt("u_HasGrassTex", 1);
                        } else {
                            if (m_WhiteTexture) m_WhiteTexture->Bind(0);
                            m_GrassShader->SetInt("u_HasGrassTex", 0);
                        }
                        m_GrassShader->SetInt("u_GrassTex", 0);

                        glDisable(GL_CULL_FACE);
                        terrain.GrassMesh->Bind();
                        Heron::RenderCommand::DrawIndexed(terrain.GrassMesh);
                        glEnable(GL_CULL_FACE);
                    }
                } else {
                    m_MeshShader->SetMat4("u_Model", model);
                    m_MeshShader->SetFloat4("u_Color", glm::vec4(1.0f));
                    auto pass = m_VulkanSwapchain->GetRenderPass();
                    auto vkShader = std::static_pointer_cast<Heron::VulkanShader>(m_MeshShader);
                    vkShader->BuildPipeline(pass, terrain.Mesh->GetVertexBuffers()[0]->GetLayout(), true, false);
                    if (!terrain.Texture && !terrain.TexturePath.empty()) {
                        terrain.Texture = Heron::Texture2D::Create(terrain.TexturePath);
                    }
                    if (terrain.Texture) terrain.Texture->Bind(0);
                    else if (m_WhiteTexture) m_WhiteTexture->Bind(0);
                    m_MeshShader->SetInt("u_Texture", 0);
                    terrain.Mesh->Bind();
                    vkShader->Bind();
                    Heron::RenderCommand::DrawIndexed(terrain.Mesh);
                }
            }
        }

        if (!isVulkan) {
            glm::vec3 camRight = m_Camera.GetRightDirection();
            glm::vec3 camUp = m_Camera.GetUpDirection();
            if (m_ViewMode == ViewMode::Game) {
                auto cameraView = m_ActiveScene->GetRegistry().view<Heron::TransformComponent, Heron::CameraComponent>();
                for (auto camEnt : cameraView) {
                    if (cameraView.get<Heron::CameraComponent>(camEnt).Primary) {
                        Heron::Entity ce{ camEnt, m_ActiveScene.get() };
                        glm::vec3 sc, tr, sk; glm::quat rot; glm::vec4 persp;
                        glm::decompose(ce.GetWorldTransform(), sc, rot, tr, sk, persp);
                        camRight = rot * glm::vec3(1.0f, 0.0f, 0.0f);
                        camUp    = rot * glm::vec3(0.0f, 1.0f, 0.0f);
                        break;
                    }
                }
            }
            RenderParticles(terrainViewProj, camRight, camUp, terrainCamPos,
                            terrainLighting.FogEnabled, terrainLighting.FogColor, terrainLighting.FogDensity);
        }
    }

	// 2) Draw infinite grid (only in Scene mode)
	if (m_ViewMode == ViewMode::Scene) {
		if (isVulkan && m_VulkanSwapchain) {
			auto vkShader = std::static_pointer_cast<Heron::VulkanShader>(m_GridShader);
			vkShader->BuildPipeline(m_VulkanSwapchain->GetRenderPass(), m_GridVAO->GetVertexBuffers()[0]->GetLayout(), true, false);
		}

		// Bind dummy texture to slot 0 for Vulkan descriptor set validation
		if (m_WhiteTexture) m_WhiteTexture->Bind(0);

		m_GridShader->Bind();
		if (!isVulkan) {
			glm::mat4 view = m_Camera.GetViewMatrix();
			glm::mat4 proj = m_Camera.GetProjection();
			m_GridShader->SetMat4("u_View", view);
			m_GridShader->SetMat4("u_Proj", proj);
			m_GridShader->SetMat4("u_InvView", glm::inverse(view));
			m_GridShader->SetMat4("u_InvProj", glm::inverse(proj));
			m_GridShader->SetFloat("u_Near", 0.1f);
			m_GridShader->SetFloat("u_Far", 1000.0f);
		}
		
		m_GridVAO->Bind();
		Heron::RenderCommand::DrawIndexed(m_GridVAO);
	}

	// 3) Draw Colliders & Gizmo (only in Scene mode)
	if (m_ViewMode == ViewMode::Scene) {
		DrawColliderWireframe();
		DrawGizmo();
	}

	if (isVulkan) {
		m_VulkanSwapchain->EndFrame();
	} else {
		glDisable(GL_BLEND);

		const auto& uiElements = Heron::UISystem::GetElements();
		if (!uiElements.empty()) {
			glUseProgram(0);
			glBindVertexArray(0);
			glDisable(GL_DEPTH_TEST);
			glDisable(GL_CULL_FACE);

			QPainter painter(this);
			painter.setRenderHint(QPainter::Antialiasing);
			painter.setRenderHint(QPainter::TextAntialiasing);

			for (const auto& el : uiElements) {
				QColor col(
					(int)std::clamp(el.Color[0] * 255.0f, 0.0f, 255.0f),
					(int)std::clamp(el.Color[1] * 255.0f, 0.0f, 255.0f),
					(int)std::clamp(el.Color[2] * 255.0f, 0.0f, 255.0f),
					(int)std::clamp(el.Color[3] * 255.0f, 0.0f, 255.0f)
				);

				if (el.Type == Heron::UIElementType::Panel) {
					painter.setPen(QPen(QColor(46, 52, 64, 220), 1.0));
					painter.setBrush(col);
					painter.drawRoundedRect(QRectF(el.X, el.Y, el.Width, el.Height), el.Radius, el.Radius);
				} else if (el.Type == Heron::UIElementType::ProgressBar) {
					QRectF bgRect(el.X, el.Y, el.Width, el.Height);
					painter.setPen(QPen(QColor(46, 52, 64, 220), 1.0));
					painter.setBrush(QColor(18, 20, 26, 220));
					painter.drawRoundedRect(bgRect, 4.0, 4.0);

					float fillW = std::max(0.0f, el.Width * el.Value);
					if (fillW > 1.0f) {
						painter.setPen(Qt::NoPen);
						painter.setBrush(col);
						painter.drawRoundedRect(QRectF(el.X, el.Y, fillW, el.Height), 4.0, 4.0);
					}
				} else if (el.Type == Heron::UIElementType::Button) {
					QRectF btnRect(el.X, el.Y, el.Width, el.Height);
					QColor bg = el.Hovered ? QColor(37, 99, 235, 240) : QColor(31, 36, 46, 230);
					QColor border = el.Hovered ? QColor(96, 165, 250, 255) : QColor(59, 68, 84, 255);
					painter.setPen(QPen(border, 1.5));
					painter.setBrush(bg);
					painter.drawRoundedRect(btnRect, 5.0, 5.0);

					QFont f("Segoe UI", 11, QFont::DemiBold);
					painter.setFont(f);
					painter.setPen(QColor(243, 244, 246));
					painter.drawText(btnRect, Qt::AlignCenter, QString::fromStdString(el.Text));
				} else if (el.Type == Heron::UIElementType::Crosshair) {
					float cx = (float)width() * 0.5f;
					float cy = (float)height() * 0.5f;
					float half = el.Width;
					float gap = std::max(2.0f, half * 0.28f);
					painter.setPen(QPen(col, el.Height, Qt::SolidLine, Qt::RoundCap));
					painter.drawLine(QPointF(cx - half, cy), QPointF(cx - gap, cy));
					painter.drawLine(QPointF(cx + gap, cy), QPointF(cx + half, cy));
					painter.drawLine(QPointF(cx, cy - half), QPointF(cx, cy - gap));
					painter.drawLine(QPointF(cx, cy + gap), QPointF(cx, cy + half));
				} else if (el.Type == Heron::UIElementType::Text) {
					QFont f("Segoe UI");
					f.setPixelSize((int)std::max(8.0f, el.FontSize));
					f.setWeight(QFont::DemiBold);
					painter.setFont(f);
					// Subtle drop shadow for readability
					painter.setPen(QColor(0, 0, 0, 170));
					painter.drawText(QPointF(el.X + 1.0, el.Y + el.FontSize + 1.0), QString::fromStdString(el.Text));
					painter.setPen(col);
					painter.drawText(QPointF(el.X, el.Y + el.FontSize), QString::fromStdString(el.Text));
				}
			}
			painter.end();
		}
	}
}

// ============================================================
//  GAME LOOP
// ============================================================
void ViewportWidget::SetSceneState(SceneState state)
{
    HRN_CORE_INFO("ViewportWidget::SetSceneState -> {0}", (int)state);
    if (m_SceneState == state)
        return;

    m_SceneState = state;
    Heron::Ref<Heron::Scene> previousActiveScene = m_ActiveScene;

    if (m_SceneState == SceneState::Play) {
        Heron::LuaScriptEngine::ClearGameState();
        HRN_CORE_INFO("Copying Editor Scene to Active Scene...");
        m_EditorScene = m_ActiveScene;
        m_ActiveScene = Heron::Scene::Copy(m_EditorScene);
        HRN_CORE_INFO("Copy complete.");
        
        bool showScore = false;
        if (m_ActiveScene) {
            auto scriptView = m_ActiveScene->GetRegistry().view<Heron::NativeScriptComponent>();
            for (auto e : scriptView) {
                const auto& name = scriptView.get<Heron::NativeScriptComponent>(e).ScriptName;
                if (name == "PlayerController" || name == "ObstacleSpawner") {
                    showScore = true;
                    break;
                }
            }
        }
        if (showScore) {
            m_ScoreLabel->setText("Score: 0");
            m_ScoreLabel->show();
        } else {
            m_ScoreLabel->hide();
        }
    } else {
        Heron::LuaScriptEngine::ClearGameState();
        Heron::Input::SetCursorMode(Heron::CursorMode::Normal);
        // Stop all music when leaving Play mode
        if (m_ActiveScene) {
            auto& reg = m_ActiveScene->GetRegistry();
            auto audioView = reg.view<Heron::AudioComponent>();
            for (auto e : audioView) {
                auto& ac = audioView.get<Heron::AudioComponent>(e);
                if (ac.WasPlaying) {
                    Heron::AudioSystem::StopTrack((uint32_t)(entt::entity)e);
                    ac.WasPlaying = false;
                    ac.CurrentTrackIndex = -1;
                }
            }
        }
        m_ActiveScene = m_EditorScene;
        m_ScoreLabel->hide();
    }

    m_SelectedEntity = {};
    m_FrameTimer.restart();
    Heron::UISystem::Clear();
    emit SceneChanged(m_ActiveScene.get());
    emit EntitySpawned(); // Quick hack to refresh hierarchy and properties
}

void ViewportWidget::updateGameLoop()
{
    float dt = 0.016f;
    if (m_FrameTimer.isValid()) {
        dt = (float)m_FrameTimer.restart() / 1000.0f;
        dt = std::clamp(dt, 0.001f, 0.05f);
    } else {
        m_FrameTimer.start();
    }
    m_ElapsedTime += dt;
    Heron::UISystem::SetViewportSize(width(), height());
    if (m_ActiveScene) {
        // Keep 3D audio listener synced to Editor Camera when in Scene view (or if no primary CameraComponent exists)
        bool hasPrimaryCam = false;
        auto camView = m_ActiveScene->GetRegistry().view<Heron::CameraComponent>();
        for (auto ce : camView) {
            if (camView.get<Heron::CameraComponent>(ce).Primary) { hasPrimaryCam = true; break; }
        }
        if (m_ViewMode == ViewMode::Scene || !hasPrimaryCam) {
            glm::vec3 pos = m_Camera.GetPosition();
            glm::vec3 fwd = m_Camera.GetForwardDirection();
            glm::vec3 up  = m_Camera.GetUpDirection();
            Heron::AudioSystem::SetListenerTransform(pos.x, pos.y, pos.z, fwd.x, fwd.y, fwd.z, up.x, up.y, up.z);
        }

        Heron::UISystem::BeginFrame();
        if (m_SceneState == SceneState::Play) {
            m_ActiveScene->OnUpdateRuntime(dt);
            Heron::UISystem::ConsumeClick();

            std::string nextScene = m_ActiveScene->ConsumePendingSceneLoad();
            if (!nextScene.empty() && QFileInfo::exists(QString::fromStdString(nextScene))) {
                auto audioView = m_ActiveScene->GetRegistry().view<Heron::AudioComponent>();
                for (auto e : audioView) {
                    auto& ac = audioView.get<Heron::AudioComponent>(e);
                    if (ac.WasPlaying) {
                        Heron::AudioSystem::StopTrack((uint32_t)(entt::entity)e);
                        ac.WasPlaying = false;
                        ac.CurrentTrackIndex = -1;
                    }
                }
                Heron::Ref<Heron::Scene> next = Heron::CreateRef<Heron::Scene>();
                Heron::SceneSerializer serializer(next);
                if (serializer.Deserialize(nextScene)) {
                    m_ActiveScene = next;
                    m_SelectedEntity = {};
                    Heron::UISystem::Clear();
                    emit SceneChanged(m_ActiveScene.get());
                    emit EntitySpawned();
                }
            }
        } else {
            m_ActiveScene->OnUpdateEditor(dt);

            // Smooth RMB + WASD/QE Editor Fly Camera in Scene View
            if (m_ViewMode == ViewMode::Scene && m_RightMouseDown && !m_PressedKeys.isEmpty()) {
                float speed = m_Camera.GetFlySpeed();
                if (m_PressedKeys.contains(Qt::Key_Shift)) speed *= 2.5f;
                if (m_PressedKeys.contains(Qt::Key_Control)) speed *= 0.35f;
                float step = speed * dt;
                glm::vec3 move(0.0f);
                if (m_PressedKeys.contains(Qt::Key_W) || m_PressedKeys.contains(Qt::Key_Up))    move += m_Camera.GetForwardDirection() * step;
                if (m_PressedKeys.contains(Qt::Key_S) || m_PressedKeys.contains(Qt::Key_Down))  move -= m_Camera.GetForwardDirection() * step;
                if (m_PressedKeys.contains(Qt::Key_D) || m_PressedKeys.contains(Qt::Key_Right)) move += m_Camera.GetRightDirection() * step;
                if (m_PressedKeys.contains(Qt::Key_A) || m_PressedKeys.contains(Qt::Key_Left))  move -= m_Camera.GetRightDirection() * step;
                if (m_PressedKeys.contains(Qt::Key_E)) move += glm::vec3(0.0f, 1.0f, 0.0f) * step;
                if (m_PressedKeys.contains(Qt::Key_Q)) move -= glm::vec3(0.0f, 1.0f, 0.0f) * step;
                if (glm::length(move) > 0.0f) {
                    m_Camera.Move(move);
                    m_RightClickDragged = true;
                }
            }

            if (m_ViewMode == ViewMode::Game) {
                auto uiView = m_ActiveScene->GetRegistry().view<Heron::UIWidgetComponent>();
                for (auto e : uiView) {
                    const auto& w = uiView.get<Heron::UIWidgetComponent>(e);
                    if (!w.Visible) continue;
                    if (w.Type == Heron::UIWidgetType::Panel) {
                        Heron::UISystem::Panel(w.Position[0], w.Position[1], w.Size[0], w.Size[1],
                                               w.Color[0], w.Color[1], w.Color[2], w.Color[3]);
                    } else if (w.Type == Heron::UIWidgetType::ProgressBar) {
                        Heron::UISystem::ProgressBar(w.Position[0], w.Position[1], w.Size[0], w.Size[1],
                                                     w.Value, w.Color[0], w.Color[1], w.Color[2], w.Color[3]);
                    } else if (w.Type == Heron::UIWidgetType::Crosshair) {
                        Heron::UISystem::Crosshair(w.Size[0] * 0.1f, 2.0f,
                                                   w.Color[0], w.Color[1], w.Color[2], w.Color[3]);
                    } else {
                        Heron::UISystem::Text(w.Text, w.Position[0], w.Position[1], w.FontSize,
                                              w.Color[0], w.Color[1], w.Color[2], w.Color[3]);
                    }
                }
            }
        }
    }
    update();
}

// ============================================================
//  CONTEXT MENU — Right-click to spawn primitives
// ============================================================
void ViewportWidget::ShowContextMenu(const QPoint& pos)
{
    QMenu menu(this);

    if (m_SelectedEntity && m_SceneState == SceneState::Edit) {
        QAction* focusAction = menu.addAction("Focus Selected (F)");
        QAction* dupAction = menu.addAction("Duplicate Selected (Ctrl+D)");
        QAction* delAction = menu.addAction("Delete Selected (Del)");
        connect(focusAction, &QAction::triggered, this, &ViewportWidget::FocusSelectedEntity);
        connect(dupAction, &QAction::triggered, this, &ViewportWidget::DuplicateSelectedEntity);
        connect(delAction, &QAction::triggered, this, &ViewportWidget::DeleteSelectedEntity);
        menu.addSeparator();
    }

    QAction* cubeAction = menu.addAction("Add Cube");
    QAction* planeAction = menu.addAction("Add Plane");
    QAction* cylinderAction = menu.addAction("Add Cylinder");
    QAction* sphereAction = menu.addAction("Add Sphere");
    QAction* terrainAction = menu.addAction("Add Terrain");

    menu.addSeparator();
    QAction* cameraAction = menu.addAction("Add Camera");
    QAction* audioAction = menu.addAction("Add Audio Source");
    QAction* uiAction = menu.addAction("Add UI Widget");
    QAction* emptyAction = menu.addAction("Add Empty Entity");

    connect(cubeAction, &QAction::triggered, this, &ViewportWidget::spawnCube);
    connect(planeAction, &QAction::triggered, this, &ViewportWidget::spawnPlane);
    connect(cylinderAction, &QAction::triggered, this, &ViewportWidget::spawnCylinder);
    connect(uiAction, &QAction::triggered, this, [this]() {
        auto before = Heron::Scene::Copy(m_ActiveScene);
        m_SpawnCounter++;
        auto entity = m_ActiveScene->CreateEntity("HUD_Widget_" + std::to_string(m_SpawnCounter));
        entity.AddComponent<Heron::UIWidgetComponent>();
        m_SelectedEntity = entity;
        emit SceneMutationCommitted("Create UI Widget", before);
        emit EntitySpawned();
        emit EntitySelected(entity);
    });
    connect(audioAction, &QAction::triggered, this, [this]() {
        auto before = Heron::Scene::Copy(m_ActiveScene);
        m_SpawnCounter++;
        auto entity = m_ActiveScene->CreateEntity("AudioSource_" + std::to_string(m_SpawnCounter));
        entity.AddComponent<Heron::AudioComponent>();
        m_SelectedEntity = entity;
        emit SceneMutationCommitted("Create Audio Source", before);
        emit EntitySpawned();
        emit PropertiesChanged();
    });
    connect(terrainAction, &QAction::triggered, this, [this]() {
        auto before = Heron::Scene::Copy(m_ActiveScene);
        m_SpawnCounter++;
        auto entity = m_ActiveScene->CreateEntity("Terrain_" + std::to_string(m_SpawnCounter));
        auto& tc = entity.GetComponent<Heron::TransformComponent>();
        tc.Translation[0] = -50.0f;
        tc.Translation[2] = -50.0f;
        auto& terrain = entity.AddComponent<Heron::TerrainComponent>();
        terrain.Size = 100.0f;
        terrain.HeightScale = 20.0f;
        terrain.Resolution = 100;
        terrain.TextureTiling = 12.0f;
        m_SelectedEntity = entity;
        emit SceneMutationCommitted("Create Terrain", before);
        emit EntitySpawned();
        emit PropertiesChanged();
    });
    connect(sphereAction, &QAction::triggered, this, [this]() {
        auto before = Heron::Scene::Copy(m_ActiveScene);
        m_SpawnCounter++;
        auto entity = m_ActiveScene->CreateEntity("Sphere_" + std::to_string(m_SpawnCounter));
        auto& mesh = entity.AddComponent<Heron::MeshComponent>(Heron::PrimitiveType::Sphere);
        mesh.Color[0] = 0.55f; mesh.Color[1] = 0.65f; mesh.Color[2] = 0.8f; mesh.Color[3] = 1.0f;
        m_SelectedEntity = entity;
        emit SceneMutationCommitted("Create Sphere", before);
        emit EntitySpawned();
        emit PropertiesChanged();
    });
    connect(cameraAction, &QAction::triggered, this, [this]() {
        auto before = Heron::Scene::Copy(m_ActiveScene);
        m_SpawnCounter++;
        auto entity = m_ActiveScene->CreateEntity("Camera_" + std::to_string(m_SpawnCounter));
        
        // Add camera component
        auto& cam = entity.AddComponent<Heron::CameraComponent>();
        cam.Primary = true;
        cam.FOV = 45.0f;
        cam.NearClip = 0.1f;
        cam.FarClip = 1000.0f;
        
        // Align to current editor viewport camera
        auto& transform = entity.GetComponent<Heron::TransformComponent>();
        glm::vec3 camPos = m_Camera.GetPosition();
        transform.Translation[0] = camPos.x;
        transform.Translation[1] = camPos.y;
        transform.Translation[2] = camPos.z;
        
        // Set rotation from editor camera pitch/yaw
        transform.Rotation[0] = -m_Camera.GetPitch();  // Pitch (X rotation)
        transform.Rotation[1] = -m_Camera.GetYaw();    // Yaw (Y rotation)
        transform.Rotation[2] = 0.0f;                   // No roll
        
        m_SelectedEntity = entity;
        emit SceneMutationCommitted("Create Camera", before);
        emit EntitySpawned();
        emit EntitySelected(entity);
    });
    connect(emptyAction, &QAction::triggered, this, [this]() {
        auto before = Heron::Scene::Copy(m_ActiveScene);
        m_SpawnCounter++;
        m_SelectedEntity = m_ActiveScene->CreateEntity("Empty_" + std::to_string(m_SpawnCounter));
        emit SceneMutationCommitted("Create Empty Entity", before);
        emit EntitySpawned();
        emit PropertiesChanged();
    });

    menu.exec(mapToGlobal(pos));
}

void ViewportWidget::spawnCube()
{
    auto before = Heron::Scene::Copy(m_ActiveScene);
    m_SpawnCounter++;
    auto entity = m_ActiveScene->CreateEntity("Cube_" + std::to_string(m_SpawnCounter));
    auto& mesh = entity.AddComponent<Heron::MeshComponent>(Heron::PrimitiveType::Cube);
    mesh.Color[0] = 0.6f; mesh.Color[1] = 0.65f; mesh.Color[2] = 0.75f; mesh.Color[3] = 1.0f;
    m_SelectedEntity = entity;
    emit SceneMutationCommitted("Create Cube", before);
    emit EntitySpawned();
    emit PropertiesChanged();
}

void ViewportWidget::spawnPlane()
{
    auto before = Heron::Scene::Copy(m_ActiveScene);
    m_SpawnCounter++;
    auto entity = m_ActiveScene->CreateEntity("Plane_" + std::to_string(m_SpawnCounter));
    auto& mesh = entity.AddComponent<Heron::MeshComponent>(Heron::PrimitiveType::Plane);
    mesh.Color[0] = 0.45f; mesh.Color[1] = 0.55f; mesh.Color[2] = 0.45f; mesh.Color[3] = 1.0f;
    m_SelectedEntity = entity;
    emit SceneMutationCommitted("Create Plane", before);
    emit EntitySpawned();
    emit PropertiesChanged();
}

void ViewportWidget::spawnCylinder()
{
    auto before = Heron::Scene::Copy(m_ActiveScene);
    m_SpawnCounter++;
    auto entity = m_ActiveScene->CreateEntity("Cylinder_" + std::to_string(m_SpawnCounter));
    auto& mesh = entity.AddComponent<Heron::MeshComponent>(Heron::PrimitiveType::Cylinder);
    mesh.Color[0] = 0.7f; mesh.Color[1] = 0.5f; mesh.Color[2] = 0.4f; mesh.Color[3] = 1.0f;
    m_SelectedEntity = entity;
    emit SceneMutationCommitted("Create Cylinder", before);
    emit EntitySpawned();
    emit PropertiesChanged();
}

void ViewportWidget::CancelActiveDrags()
{
    m_GizmoDragging = false;
    m_ActiveGizmoAxis = -1;
    m_TerrainBrushing = false;
    m_RightMouseDown = false;
    m_PressedKeys.clear();
}

void ViewportWidget::FocusSelectedEntity()
{
    if (!m_ActiveScene || !m_SelectedEntity || !m_SelectedEntity.HasComponent<Heron::TransformComponent>()) return;

    glm::mat4 world = m_SelectedEntity.GetWorldTransform();
    glm::vec3 target(world[3]);
    float dist = 10.0f;

    if (m_SelectedEntity.HasComponent<Heron::TerrainComponent>()) {
        auto& tc = m_SelectedEntity.GetComponent<Heron::TerrainComponent>();
        target += glm::vec3(tc.Size * 0.5f, tc.HeightScale * 0.25f, tc.Size * 0.5f);
        dist = std::max(25.0f, tc.Size * 0.75f);
    } else {
        auto& tr = m_SelectedEntity.GetComponent<Heron::TransformComponent>();
        float maxScale = std::max({ std::abs(tr.Scale[0]), std::abs(tr.Scale[1]), std::abs(tr.Scale[2]), 1.0f });
        dist = glm::clamp(maxScale * 4.5f, 6.0f, 65.0f);
    }

    m_Camera.FocusOn(target, dist);
    update();
}

void ViewportWidget::SetCameraPreset(Heron::EditorCamera::ViewPreset preset)
{
    glm::vec3 target(0.0f);
    float dist = 28.0f;
    if (m_ActiveScene && m_SelectedEntity && m_SelectedEntity.HasComponent<Heron::TransformComponent>()) {
        target = glm::vec3(m_SelectedEntity.GetWorldTransform()[3]);
        if (m_SelectedEntity.HasComponent<Heron::TerrainComponent>()) {
            auto& tc = m_SelectedEntity.GetComponent<Heron::TerrainComponent>();
            target += glm::vec3(tc.Size * 0.5f, 0.0f, tc.Size * 0.5f);
            dist = std::max(40.0f, tc.Size * 0.85f);
        } else {
            dist = 14.0f;
        }
    }
    m_Camera.SetPreset(preset, target, dist);
    update();
}

void ViewportWidget::AlignViewToSelectedCamera()
{
    if (!m_ActiveScene) return;
    Heron::Entity camEnt;
    if (m_SelectedEntity && m_SelectedEntity.HasComponent<Heron::CameraComponent>()) {
        camEnt = m_SelectedEntity;
    } else {
        auto camView = m_ActiveScene->GetRegistry().view<Heron::CameraComponent>();
        for (auto e : camView) {
            if (camView.get<Heron::CameraComponent>(e).Primary) {
                camEnt = Heron::Entity{ e, m_ActiveScene.get() };
                break;
            }
        }
    }
    if (!camEnt || !camEnt.HasComponent<Heron::TransformComponent>()) return;

    glm::vec3 sc, tr, sk; glm::quat rot; glm::vec4 persp;
    glm::decompose(camEnt.GetWorldTransform(), sc, rot, tr, sk, persp);
    glm::vec3 euler = glm::eulerAngles(rot);
    m_Camera.SetPosition(tr);
    m_Camera.SetAngles(-euler.x, -euler.y);
    update();
}

void ViewportWidget::AlignSelectedCameraToView()
{
    if (!m_ActiveScene) return;
    Heron::Entity camEnt;
    if (m_SelectedEntity && m_SelectedEntity.HasComponent<Heron::CameraComponent>()) {
        camEnt = m_SelectedEntity;
    } else {
        auto camView = m_ActiveScene->GetRegistry().view<Heron::CameraComponent>();
        for (auto e : camView) {
            if (camView.get<Heron::CameraComponent>(e).Primary) {
                camEnt = Heron::Entity{ e, m_ActiveScene.get() };
                break;
            }
        }
    }
    if (!camEnt || !camEnt.HasComponent<Heron::TransformComponent>()) return;

    auto before = Heron::Scene::Copy(m_ActiveScene);
    auto& tc = camEnt.GetComponent<Heron::TransformComponent>();
    glm::vec3 camPos = m_Camera.GetPosition();
    tc.Translation[0] = camPos.x;
    tc.Translation[1] = camPos.y;
    tc.Translation[2] = camPos.z;
    tc.Rotation[0] = -m_Camera.GetPitch();
    tc.Rotation[1] = -m_Camera.GetYaw();
    tc.Rotation[2] = 0.0f;

    emit SceneMutationCommitted("Align Camera to View", before);
    emit PropertiesChanged();
    update();
}

void ViewportWidget::DeleteSelectedEntity()
{
    if (!m_ActiveScene || !m_SelectedEntity || m_SceneState != SceneState::Edit) return;
    auto before = Heron::Scene::Copy(m_ActiveScene);
    m_ActiveScene->DestroyEntity(m_SelectedEntity);
    m_SelectedEntity = {};
    emit SceneMutationCommitted("Delete Entity", before);
    emit EntitySpawned();
    emit EntitySelected(m_SelectedEntity);
    update();
}

void ViewportWidget::DuplicateSelectedEntity()
{
    if (!m_ActiveScene || !m_SelectedEntity || m_SceneState != SceneState::Edit) return;
    auto before = Heron::Scene::Copy(m_ActiveScene);
    Heron::Entity dup = m_ActiveScene->DuplicateEntity(m_SelectedEntity);
    if (dup) {
        m_SelectedEntity = dup;
        emit SceneMutationCommitted("Duplicate Entity", before);
        emit EntitySpawned();
        emit EntitySelected(dup);
        update();
    }
}

// ============================================================
//  MOUSE INPUT — Pan, Rotate, Zoom + Right-click context menu
// ============================================================
void ViewportWidget::enterEvent(QEnterEvent* event)
{
    Heron::Input::SetViewportHovered(true);
    QOpenGLWidget::enterEvent(event);
}

void ViewportWidget::leaveEvent(QEvent* event)
{
    Heron::Input::SetViewportHovered(false);
    QOpenGLWidget::leaveEvent(event);
}

void ViewportWidget::mousePressEvent(QMouseEvent* event)
{
    if (m_SceneState == SceneState::Play) {
        Heron::UISystem::SetMouseState((float)event->position().x(), (float)event->position().y(),
                                       event->button() == Qt::LeftButton, event->button() == Qt::LeftButton);
    }
    if (m_ViewMode == ViewMode::Game) return;

    m_LastMousePosition = event->position();
    m_RightClickDragged = false;
    if (event->button() == Qt::RightButton) {
        m_RightMouseDown = true;
    }
    setFocus();

    if (event->button() == Qt::LeftButton && m_GizmoMode != GizmoMode::None && m_SelectedEntity && !(event->modifiers() & Qt::AltModifier)) {
        glm::vec3 startPt(0.0f);
        int hitAxis = HitTestGizmo((int)event->position().x(), (int)event->position().y(), startPt);
        if (hitAxis != -1) {
            auto& transform = m_SelectedEntity.GetComponent<Heron::TransformComponent>();
            m_ActiveGizmoAxis = hitAxis;
            m_GizmoDragging = true;
            m_DragStartPoint = startPt;
            m_DragStartEntityPos = glm::vec3(transform.Translation[0], transform.Translation[1], transform.Translation[2]);
            m_DragStartEntityRot = glm::vec3(transform.Rotation[0], transform.Rotation[1], transform.Rotation[2]);
            m_DragStartEntityScale = glm::vec3(transform.Scale[0], transform.Scale[1], transform.Scale[2]);
            return; // Consume event
        }
    }

    // Terrain Sculpting / Painting / Grass Laying (snapshot state for Undo)
#ifndef HERON_RUNTIME_ONLY
    if (event->button() == Qt::LeftButton && !(event->modifiers() & Qt::AltModifier) &&
        m_SelectedEntity && m_SelectedEntity.HasComponent<Heron::TerrainComponent>() &&
        m_TerrainEditorPanel && m_TerrainEditorPanel->isVisible()) {
        auto& terrain = m_SelectedEntity.GetComponent<Heron::TerrainComponent>();
        if (!m_TerrainBrushing) {
            m_BrushEntityId = (entt::entity)m_SelectedEntity;
            m_BrushEntityTag = m_SelectedEntity.HasComponent<Heron::TagComponent>()
                ? m_SelectedEntity.GetComponent<Heron::TagComponent>().Tag : "";
            m_BrushStartHeights = terrain.RuntimeHeightData;
            m_BrushStartSplat = terrain.SplatmapData;
            m_BrushStartGrass = terrain.GrassInstances;
            m_TerrainBrushing = true;
        }
        if (ApplyTerrainBrush((int)event->position().x(), (int)event->position().y())) {
            return; // Consume event
        }
        m_TerrainBrushing = false;
        m_BrushStartHeights.clear();
        m_BrushStartSplat.clear();
        m_BrushStartGrass.clear();
    }
#endif

    // Viewport Click-to-Select (Ray Picking)
    if (event->button() == Qt::LeftButton && !(event->modifiers() & Qt::AltModifier)) {
        Heron::Entity picked = PickEntityAt((int)event->position().x(), (int)event->position().y());
        m_SelectedEntity = picked;
        emit EntitySelected(m_SelectedEntity);
        update();
    }
}

bool ViewportWidget::ApplyTerrainBrush(int mouseX, int mouseY)
{
#ifdef HERON_RUNTIME_ONLY
    (void)mouseX; (void)mouseY;
    return false;
#else
    if (!m_SelectedEntity || !m_SelectedEntity.HasComponent<Heron::TerrainComponent>()) return false;
    if (!m_TerrainEditorPanel || !m_TerrainEditorPanel->isVisible()) return false;

    glm::vec3 rayOrigin, rayDir;
    ScreenToWorldRay(mouseX, mouseY, rayOrigin, rayDir);

    auto& terrain = m_SelectedEntity.GetComponent<Heron::TerrainComponent>();
    auto& transform = m_SelectedEntity.GetComponent<Heron::TransformComponent>();

    glm::vec3 hitPoint;
    if (!Heron::TerrainGenerator::Raycast(terrain, transform, rayOrigin, rayDir, hitPoint)) {
        return false;
    }

    if (Heron::RendererAPI::GetAPI() == Heron::RendererAPI::API::OpenGL) {
        makeCurrent();
    }

    float radius = m_TerrainEditorPanel->GetBrushSize();
    float strength = m_TerrainEditorPanel->GetBrushStrength();
    auto mode = m_TerrainEditorPanel->GetToolMode();

    if (mode == TerrainEditorPanel::ToolMode::Sculpt) {
        Heron::TerrainGenerator::Sculpt(terrain, hitPoint, (int)m_TerrainEditorPanel->GetActiveBrush(), radius, strength);
        Heron::TerrainGenerator::UpdateMesh(terrain);
    } else if (mode == TerrainEditorPanel::ToolMode::Paint) {
        Heron::TerrainGenerator::PaintTexture(terrain, hitPoint, m_TerrainEditorPanel->GetPaintLayer(), radius, strength);
    } else if (mode == TerrainEditorPanel::ToolMode::Grass) {
        Heron::TerrainGenerator::PaintGrass(
            terrain, hitPoint, radius,
            m_TerrainEditorPanel->GetGrassDensity(),
            m_TerrainEditorPanel->GetGrassBladeScale(),
            m_TerrainEditorPanel->IsGrassErase()
        );
        Heron::TerrainGenerator::BuildGrassMesh(terrain);
    }

    emit PropertiesChanged();
    update();
    return true;
#endif
}

void ViewportWidget::mouseReleaseEvent(QMouseEvent* event)
{
    if (m_ViewMode == ViewMode::Game) return;

    if (m_GizmoDragging && event->button() == Qt::LeftButton) {
        if (m_SelectedEntity && m_SelectedEntity.HasComponent<Heron::TransformComponent>()) {
            auto& tc = m_SelectedEntity.GetComponent<Heron::TransformComponent>();
            glm::vec3 newPos(tc.Translation[0], tc.Translation[1], tc.Translation[2]);
            glm::vec3 newRot(tc.Rotation[0], tc.Rotation[1], tc.Rotation[2]);
            glm::vec3 newScale(tc.Scale[0], tc.Scale[1], tc.Scale[2]);
            if (newPos != m_DragStartEntityPos || newRot != m_DragStartEntityRot || newScale != m_DragStartEntityScale) {
                emit TransformCommitted(m_SelectedEntity,
                                        m_DragStartEntityPos, m_DragStartEntityRot, m_DragStartEntityScale,
                                        newPos, newRot, newScale);
            }
        }
        m_GizmoDragging = false;
        m_ActiveGizmoAxis = -1;
    }

    if (m_TerrainBrushing && event->button() == Qt::LeftButton) {
        if (m_ActiveScene && m_ActiveScene->GetRegistry().valid(m_BrushEntityId)) {
            Heron::Entity ent{ m_BrushEntityId, m_ActiveScene.get() };
            if (ent.HasComponent<Heron::TerrainComponent>()) {
                auto& terrain = ent.GetComponent<Heron::TerrainComponent>();
                if (terrain.RuntimeHeightData != m_BrushStartHeights ||
                    terrain.SplatmapData != m_BrushStartSplat ||
                    terrain.GrassInstances.size() != m_BrushStartGrass.size()) {
                    emit TerrainStrokeCommitted(m_BrushEntityId, m_BrushEntityTag,
                                                std::move(m_BrushStartHeights), std::move(m_BrushStartSplat), std::move(m_BrushStartGrass),
                                                terrain.RuntimeHeightData, terrain.SplatmapData, terrain.GrassInstances);
                }
            }
        }
        m_TerrainBrushing = false;
        m_BrushStartHeights.clear();
        m_BrushStartSplat.clear();
        m_BrushStartGrass.clear();
    }

    if (event->button() == Qt::RightButton) {
        m_RightMouseDown = false;
    }

    // Show context menu only if right-click released without dragging
    if (event->button() == Qt::RightButton && !m_RightClickDragged) {
        ShowContextMenu(event->pos());
    }
}

void ViewportWidget::mouseMoveEvent(QMouseEvent* event)
{
    if (m_SceneState == SceneState::Play) {
        Heron::UISystem::SetMouseState((float)event->position().x(), (float)event->position().y(),
                                       (event->buttons() & Qt::LeftButton) != 0, false);
    }
    if (m_ViewMode == ViewMode::Game) return;

    QPointF currentPosition = event->position();
    glm::vec2 delta = {
        (float)(currentPosition.x() - m_LastMousePosition.x()),
        (float)(currentPosition.y() - m_LastMousePosition.y())
    };

    // Check if the mouse actually moved (dead zone of 2px to avoid accidental drags)
    if (glm::length(delta) > 2.0f && (event->buttons() & Qt::RightButton)) {
        m_RightClickDragged = true;
    }

    if (m_GizmoDragging && m_SelectedEntity) {
        glm::vec3 rayOrigin, rayDir;
        ScreenToWorldRay(currentPosition.x(), currentPosition.y(), rayOrigin, rayDir);

        auto& transform = m_SelectedEntity.GetComponent<Heron::TransformComponent>();

        if (m_GizmoMode == GizmoMode::Translate) {
            glm::vec3 axis(0.0f);
            if (m_ActiveGizmoAxis == 0) axis = glm::vec3(1,0,0);
            if (m_ActiveGizmoAxis == 1) axis = glm::vec3(0,1,0);
            if (m_ActiveGizmoAxis == 2) axis = glm::vec3(0,0,1);

            float t;
            RayLineDistance(rayOrigin, rayDir, m_DragStartEntityPos, axis, t);
            
            glm::vec3 projectedPoint = m_DragStartEntityPos + axis * t;
            glm::vec3 deltaTrans = projectedPoint - m_DragStartPoint;
            
            transform.Translation[m_ActiveGizmoAxis] = SnapToIncrement(m_DragStartEntityPos[m_ActiveGizmoAxis] + deltaTrans[m_ActiveGizmoAxis], 0.01f);
        }
        else if (m_GizmoMode == GizmoMode::Scale) {
            if (m_ActiveGizmoAxis >= 0 && m_ActiveGizmoAxis <= 2) {
                glm::vec3 axis(0.0f);
                axis[m_ActiveGizmoAxis] = 1.0f;
                float t = 0.0f;
                RayLineDistance(rayOrigin, rayDir, m_DragStartEntityPos, axis, t);
                glm::vec3 projectedPoint = m_DragStartEntityPos + axis * t;
                float dragDist = glm::dot(projectedPoint - m_DragStartPoint, axis);
                float scaleDelta = SnapToIncrement(dragDist, 0.01f);
                transform.Scale[m_ActiveGizmoAxis] = std::max(0.01f, m_DragStartEntityScale[m_ActiveGizmoAxis] + scaleDelta);
            } else {
                float scaleDelta = SnapToIncrement((delta.x - delta.y) * 0.02f, 0.01f);
                m_DragStartEntityScale += glm::vec3(scaleDelta);
                transform.Scale[0] = std::max(0.01f, m_DragStartEntityScale.x);
                transform.Scale[1] = std::max(0.01f, m_DragStartEntityScale.y);
                transform.Scale[2] = std::max(0.01f, m_DragStartEntityScale.z);
            }
        }
        else if (m_GizmoMode == GizmoMode::Rotate) {
            glm::vec3 axis(0.0f);
            if (m_ActiveGizmoAxis == 0) axis = glm::vec3(1,0,0);
            if (m_ActiveGizmoAxis == 1) axis = glm::vec3(0,1,0);
            if (m_ActiveGizmoAxis == 2) axis = glm::vec3(0,0,1);

            float t;
            if (RayPlaneIntersection(rayOrigin, rayDir, m_DragStartEntityPos, axis, t)) {
                glm::vec3 hitPoint = rayOrigin + rayDir * t;
                glm::vec3 currentVec = glm::normalize(hitPoint - m_DragStartEntityPos);
                glm::vec3 startVec = glm::normalize(m_DragStartPoint - m_DragStartEntityPos);
                
                float angle = acos(glm::clamp(glm::dot(startVec, currentVec), -1.0f, 1.0f));
                
                // Determine sign of angle using cross product
                glm::vec3 cross = glm::cross(startVec, currentVec);
                if (glm::dot(cross, axis) < 0) {
                    angle = -angle;
                }
                
                // Snap to integer degrees
                float newAngleDeg = glm::degrees(m_DragStartEntityRot[m_ActiveGizmoAxis] + angle);
                newAngleDeg = SnapToIncrement(newAngleDeg, 1.0f);
                
                transform.Rotation[m_ActiveGizmoAxis] = glm::radians(newAngleDeg);
            }
        }
        
        emit PropertiesChanged();
        update();
        m_LastMousePosition = currentPosition;
        return;
    }

    // Terrain Sculpting / Painting / Grass Drag
    bool altHeld = (event->modifiers() & Qt::AltModifier);
    if ((event->buttons() & Qt::LeftButton) && !m_GizmoDragging && !m_RightClickDragged && !altHeld) {
        if (ApplyTerrainBrush((int)currentPosition.x(), (int)currentPosition.y())) {
            m_LastMousePosition = currentPosition;
            return; // Consume event
        }
    }

    // Update gizmo hover feedback when moving mouse in Edit mode
    if (!m_GizmoDragging && !(event->buttons() & (Qt::LeftButton | Qt::RightButton | Qt::MiddleButton))) {
        glm::vec3 dummy;
        int newHover = HitTestGizmo((int)currentPosition.x(), (int)currentPosition.y(), dummy);
        if (newHover != m_HoveredGizmoAxis) {
            m_HoveredGizmoAxis = newHover;
            update();
        }
    }

    if (event->buttons() & Qt::MiddleButton) {
        m_Camera.MousePan(delta);
    }
    else if (altHeld && (event->buttons() & Qt::LeftButton)) {
        m_Camera.MousePan(delta);
    }
    else if ((event->buttons() & Qt::RightButton) && m_RightClickDragged) {
        m_Camera.MouseRotate(delta);
    }

    m_LastMousePosition = currentPosition;
    update();
}

void ViewportWidget::wheelEvent(QWheelEvent* event)
{
    if (m_ViewMode == ViewMode::Game) return;

    float delta = event->angleDelta().y() * 0.01f;
    if (m_RightMouseDown) {
        float factor = (delta > 0.0f) ? 1.15f : 0.87f;
        m_Camera.SetFlySpeed(m_Camera.GetFlySpeed() * factor);
    } else {
        m_Camera.MouseZoom(delta);
    }
    event->accept();
    update();
}

void ViewportWidget::keyPressEvent(QKeyEvent* event)
{
    m_PressedKeys.insert(event->key());

    if (m_ViewMode == ViewMode::Game) {
        QOpenGLWidget::keyPressEvent(event);
        return;
    }

    if (m_RightMouseDown) {
        // Consume WASD/QE when flying with RMB held so gizmo mode does not change
        if (event->key() == Qt::Key_Q || event->key() == Qt::Key_W || event->key() == Qt::Key_E ||
            event->key() == Qt::Key_R || event->key() == Qt::Key_A || event->key() == Qt::Key_S ||
            event->key() == Qt::Key_D) {
            event->accept();
            return;
        }
    }

    if (event->key() == Qt::Key_F && m_SceneState == SceneState::Edit) {
        FocusSelectedEntity();
        return;
    }
    if (event->key() == Qt::Key_Delete && m_SceneState == SceneState::Edit) {
        DeleteSelectedEntity();
        return;
    }
    if ((event->modifiers() & Qt::ControlModifier) && event->key() == Qt::Key_D && m_SceneState == SceneState::Edit) {
        DuplicateSelectedEntity();
        return;
    }

    if (event->key() == Qt::Key_Q) {
        m_GizmoMode = GizmoMode::None;
        emit GizmoModeChanged(m_GizmoMode);
        update();
    } else if (event->key() == Qt::Key_W) {
        m_GizmoMode = GizmoMode::Translate;
        emit GizmoModeChanged(m_GizmoMode);
        update();
    } else if (event->key() == Qt::Key_E) {
        m_GizmoMode = GizmoMode::Rotate;
        emit GizmoModeChanged(m_GizmoMode);
        update();
    } else if (event->key() == Qt::Key_R) {
        m_GizmoMode = GizmoMode::Scale;
        emit GizmoModeChanged(m_GizmoMode);
        update();
    } else {
        QOpenGLWidget::keyPressEvent(event);
    }
}

void ViewportWidget::keyReleaseEvent(QKeyEvent* event)
{
    m_PressedKeys.remove(event->key());
    QOpenGLWidget::keyReleaseEvent(event);
}

void ViewportWidget::focusOutEvent(QFocusEvent* event)
{
    m_PressedKeys.clear();
    m_RightMouseDown = false;
    QOpenGLWidget::focusOutEvent(event);
}

void ViewportWidget::dragEnterEvent(QDragEnterEvent* event)
{
    if (event->mimeData()->hasUrls()) {
        event->acceptProposedAction();
    }
}

void ViewportWidget::dropEvent(QDropEvent* event)
{
    if (!m_ActiveScene || !event->mimeData()->hasUrls()) return;

    QString filePath = event->mimeData()->urls().first().toLocalFile();
    if (filePath.isEmpty()) return;

    QFileInfo fi(filePath);
    QString ext = fi.suffix().toLower();
    QPoint dropPos = event->position().toPoint();

    if (ext == "heron") {
        emit SceneFileDropped(filePath);
        event->acceptProposedAction();
        return;
    }

    if (ext == "heronprefab") {
        auto before = Heron::Scene::Copy(m_ActiveScene);
        glm::vec3 rayOrigin, rayDir;
        ScreenToWorldRay(dropPos.x(), dropPos.y(), rayOrigin, rayDir);
        glm::vec3 spawnPos(0.0f);
        float tGround = 0.0f;
        if (RayPlaneIntersection(rayOrigin, rayDir, glm::vec3(0.0f), glm::vec3(0, 1, 0), tGround) && tGround < 150.0f) {
            spawnPos = rayOrigin + rayDir * tGround;
        }

        Heron::SceneSerializer serializer(m_ActiveScene);
        Heron::Entity spawned = serializer.InstantiatePrefab(filePath.toStdString(), spawnPos.x, spawnPos.y, spawnPos.z, true);
        if (spawned) {
            m_SelectedEntity = spawned;
            emit SceneMutationCommitted("Instantiate Prefab", before);
            emit EntitySpawned();
            emit EntitySelected(spawned);
            update();
        }
        event->acceptProposedAction();
        return;
    }

    if (ext == "obj") {
        auto before = Heron::Scene::Copy(m_ActiveScene);
        glm::vec3 rayOrigin, rayDir;
        ScreenToWorldRay(dropPos.x(), dropPos.y(), rayOrigin, rayDir);
        glm::vec3 spawnPos(0.0f);
        float tGround = 0.0f;
        if (RayPlaneIntersection(rayOrigin, rayDir, glm::vec3(0.0f), glm::vec3(0, 1, 0), tGround) && tGround < 150.0f) {
            spawnPos = rayOrigin + rayDir * tGround;
        }

        auto entity = m_ActiveScene->CreateEntity(fi.baseName().toStdString());
        auto& tc = entity.GetComponent<Heron::TransformComponent>();
        tc.Translation[0] = spawnPos.x;
        tc.Translation[1] = spawnPos.y;
        tc.Translation[2] = spawnPos.z;
        auto& mc = entity.AddComponent<Heron::MeshComponent>(Heron::PrimitiveType::Custom);
        mc.ModelPath = filePath.toStdString();

        m_SelectedEntity = entity;
        emit SceneMutationCommitted("Import Mesh", before);
        emit EntitySpawned();
        emit EntitySelected(entity);
        update();
        event->acceptProposedAction();
        return;
    }

    Heron::Entity target = PickEntityAt(dropPos.x(), dropPos.y());
    if (!target) target = m_SelectedEntity;

    if (ext == "png" || ext == "jpg" || ext == "jpeg" || ext == "bmp" || ext == "tga") {
        if (target) {
            if (Heron::RendererAPI::GetAPI() == Heron::RendererAPI::API::OpenGL) makeCurrent();
            if (target.HasComponent<Heron::TerrainComponent>()) {
                auto& tc = target.GetComponent<Heron::TerrainComponent>();
                tc.TexturePath = filePath.toStdString();
                tc.LayerTexturePaths[0] = tc.TexturePath;
                tc.LayerTextures[0] = Heron::Texture2D::Create(tc.TexturePath);
            } else if (target.HasComponent<Heron::MeshComponent>()) {
                auto& mc = target.GetComponent<Heron::MeshComponent>();
                mc.TexturePath = filePath.toStdString();
                mc.Texture = Heron::Texture2D::Create(mc.TexturePath);
            }
            m_SelectedEntity = target;
            emit EntitySelected(target);
            update();
        }
        event->acceptProposedAction();
        return;
    }

    if (ext == "lua") {
        if (target) {
            auto& lsc = target.HasComponent<Heron::LuaScriptComponent>()
                ? target.GetComponent<Heron::LuaScriptComponent>()
                : target.AddComponent<Heron::LuaScriptComponent>();
            lsc.ScriptPath = filePath.toStdString();
            lsc.Enabled = true;
            m_SelectedEntity = target;
            emit EntitySelected(target);
        }
        event->acceptProposedAction();
        return;
    }

    if (ext == "mp3" || ext == "wav" || ext == "ogg" || ext == "flac" || ext == "opus" || ext == "aiff") {
        if (target) {
            auto& ac = target.HasComponent<Heron::AudioComponent>()
                ? target.GetComponent<Heron::AudioComponent>()
                : target.AddComponent<Heron::AudioComponent>();
            ac.AudioPaths.push_back(filePath.toStdString());
            m_SelectedEntity = target;
            emit EntitySelected(target);
        }
        event->acceptProposedAction();
    }
}

bool ViewportWidget::RayAABBIntersection(const glm::vec3& origin, const glm::vec3& dir,
                                         const glm::vec3& boxMin, const glm::vec3& boxMax, float& outT)
{
    float tmin = 0.0f;
    float tmax = 1e9f;
    for (int i = 0; i < 3; ++i) {
        if (std::abs(dir[i]) < 1e-6f) {
            if (origin[i] < boxMin[i] || origin[i] > boxMax[i]) return false;
        } else {
            float invD = 1.0f / dir[i];
            float t1 = (boxMin[i] - origin[i]) * invD;
            float t2 = (boxMax[i] - origin[i]) * invD;
            if (t1 > t2) std::swap(t1, t2);
            tmin = std::max(tmin, t1);
            tmax = std::min(tmax, t2);
            if (tmin > tmax) return false;
        }
    }
    outT = tmin;
    return true;
}

Heron::Entity ViewportWidget::PickEntityAt(int mouseX, int mouseY)
{
    if (!m_ActiveScene) return {};

    glm::vec3 rayOrigin, rayDir;
    ScreenToWorldRay(mouseX, mouseY, rayOrigin, rayDir);

    Heron::Entity bestEntity;
    float bestDist = 1e9f;

    auto& reg = m_ActiveScene->GetRegistry();
    auto meshView = reg.view<Heron::TransformComponent, Heron::MeshComponent>();
    for (auto e : meshView) {
        Heron::Entity ent{ e, m_ActiveScene.get() };
        auto& mc = meshView.get<Heron::MeshComponent>(e);
        glm::mat4 world = ent.GetWorldTransform();
        float det = glm::determinant(world);
        if (std::abs(det) < 1e-8f) continue;

        glm::mat4 invWorld = glm::inverse(world);
        glm::vec3 localOrigin = glm::vec3(invWorld * glm::vec4(rayOrigin, 1.0f));
        glm::vec3 localDir = glm::vec3(invWorld * glm::vec4(rayDir, 0.0f));

        glm::vec3 bMin(-0.5f, -0.5f, -0.5f);
        glm::vec3 bMax( 0.5f,  0.5f,  0.5f);
        if (mc.Type == Heron::PrimitiveType::Plane) {
            bMin = glm::vec3(-5.0f, -0.1f, -5.0f);
            bMax = glm::vec3( 5.0f,  0.1f,  5.0f);
        }

        float tLocal = 0.0f;
        if (RayAABBIntersection(localOrigin, localDir, bMin, bMax, tLocal)) {
            glm::vec3 worldHit = glm::vec3(world * glm::vec4(localOrigin + localDir * tLocal, 1.0f));
            float worldDist = glm::length(worldHit - rayOrigin);
            if (worldDist < bestDist) {
                bestDist = worldDist;
                bestEntity = ent;
            }
        }
    }

    auto terrainView = reg.view<Heron::TransformComponent, Heron::TerrainComponent>();
    for (auto e : terrainView) {
        auto& tc = terrainView.get<Heron::TransformComponent>(e);
        auto& terrain = terrainView.get<Heron::TerrainComponent>(e);
        glm::vec3 hitLocal;
        if (Heron::TerrainGenerator::Raycast(terrain, tc, rayOrigin, rayDir, hitLocal)) {
            Heron::Entity ent{ e, m_ActiveScene.get() };
            glm::vec3 worldHit = glm::vec3(ent.GetWorldTransform() * glm::vec4(hitLocal, 1.0f));
            float worldDist = glm::length(worldHit - rayOrigin);
            if (worldDist < bestDist) {
                bestDist = worldDist;
                bestEntity = ent;
            }
        }
    }

    return bestEntity;
}

// ============================================================
//  MATH HELPERS & GIZMO DRAWING
// ============================================================

void ViewportWidget::ScreenToWorldRay(int mouseX, int mouseY, glm::vec3& outOrigin, glm::vec3& outDir)
{
    int w = width() > 0 ? width() : 1;
    int h = height() > 0 ? height() : 1;
    float x = (2.0f * mouseX) / w - 1.0f;
    float y = 1.0f - (2.0f * mouseY) / h;
    float z = 1.0f;

    glm::vec3 ray_nds = glm::vec3(x, y, z);
    glm::vec4 ray_clip = glm::vec4(ray_nds.x, ray_nds.y, -1.0, 1.0);

    float aspect = (float)w / (float)h;
    glm::mat4 projection = glm::perspective(glm::radians(45.0f), aspect, 0.1f, 1000.0f); // Editor camera
    glm::mat4 view = m_Camera.GetViewMatrix();

    glm::vec4 ray_eye = glm::inverse(projection) * ray_clip;
    ray_eye = glm::vec4(ray_eye.x, ray_eye.y, -1.0, 0.0);

    glm::vec3 ray_wor = glm::vec3(glm::inverse(view) * ray_eye);
    ray_wor = glm::normalize(ray_wor);

    outOrigin = m_Camera.GetPosition();
    outDir = ray_wor;
}

float ViewportWidget::RayLineDistance(const glm::vec3& rayOrigin, const glm::vec3& rayDir, const glm::vec3& lineOrigin, const glm::vec3& lineDir, float& tLine)
{
    glm::vec3 w0 = rayOrigin - lineOrigin;
    float a = glm::dot(rayDir, rayDir);
    float b = glm::dot(rayDir, lineDir);
    float c = glm::dot(lineDir, lineDir);
    float d = glm::dot(rayDir, w0);
    float e = glm::dot(lineDir, w0);

    float denom = a * c - b * b;
    if (denom < 1e-6f) { // Parallel
        tLine = 0;
        return glm::length(w0 - rayDir * glm::dot(rayDir, w0));
    }

    float sc = (b * e - c * d) / denom;
    float tc = (a * e - b * d) / denom;

    tLine = tc;
    glm::vec3 pRay = rayOrigin + rayDir * sc;
    glm::vec3 pLine = lineOrigin + lineDir * tc;
    return glm::length(pRay - pLine);
}

bool ViewportWidget::RayPlaneIntersection(const glm::vec3& rayOrigin, const glm::vec3& rayDir, const glm::vec3& planeOrigin, const glm::vec3& planeNormal, float& t)
{
    float denom = glm::dot(planeNormal, rayDir);
    if (std::abs(denom) > 1e-6) {
        glm::vec3 p0l0 = planeOrigin - rayOrigin;
        t = glm::dot(p0l0, planeNormal) / denom;
        return t >= 0;
    }
    return false;
}

float ViewportWidget::SnapToIncrement(float value, float increment)
{
    if (increment <= 0.0f) return value;
    return std::round(value / increment) * increment;
}

float ViewportWidget::GetGizmoScale(const glm::vec3& objPos) const
{
    float dist = glm::length(m_Camera.GetPosition() - objPos);
    return std::clamp(dist * 0.16f, 0.8f, 30.0f);
}

int ViewportWidget::HitTestGizmo(int mouseX, int mouseY, glm::vec3& outStartPoint)
{
    if (m_GizmoMode == GizmoMode::None || !m_SelectedEntity || !m_SelectedEntity.HasComponent<Heron::TransformComponent>())
        return -1;

    auto& transform = m_SelectedEntity.GetComponent<Heron::TransformComponent>();
    glm::vec3 objPos(transform.Translation[0], transform.Translation[1], transform.Translation[2]);

    glm::vec3 rayOrigin, rayDir;
    ScreenToWorldRay(mouseX, mouseY, rayOrigin, rayDir);

    float s = GetGizmoScale(objPos);
    float bestDist = 1e9f;
    int hitAxis = -1;

    if (m_GizmoMode == GizmoMode::Translate || m_GizmoMode == GizmoMode::Scale) {
        if (m_GizmoMode == GizmoMode::Scale) {
            float centerHalf = s * 0.14f;
            float tCenter = 0.0f;
            if (RayAABBIntersection(rayOrigin, rayDir, objPos - glm::vec3(centerHalf), objPos + glm::vec3(centerHalf), tCenter)) {
                outStartPoint = rayOrigin + rayDir * tCenter;
                return 3;
            }
        }

        const float hitThresh = s * 0.14f;
        const float maxLen = s * 1.25f;
        glm::vec3 axes[3] = { glm::vec3(1,0,0), glm::vec3(0,1,0), glm::vec3(0,0,1) };
        for (int i = 0; i < 3; ++i) {
            float tAxis = 0.0f;
            float d = RayLineDistance(rayOrigin, rayDir, objPos, axes[i], tAxis);
            if (d < hitThresh && tAxis > s * 0.08f && tAxis < maxLen && d < bestDist) {
                bestDist = d;
                hitAxis = i;
                outStartPoint = objPos + axes[i] * tAxis;
            }
        }
    } else if (m_GizmoMode == GizmoMode::Rotate) {
        const float radius = s * 0.85f;
        const float ringThresh = s * 0.16f;
        glm::vec3 normals[3] = { glm::vec3(1,0,0), glm::vec3(0,1,0), glm::vec3(0,0,1) };
        for (int i = 0; i < 3; ++i) {
            float tPlane = 0.0f;
            if (RayPlaneIntersection(rayOrigin, rayDir, objPos, normals[i], tPlane)) {
                glm::vec3 hitPt = rayOrigin + rayDir * tPlane;
                float distToRing = std::abs(glm::length(hitPt - objPos) - radius);
                if (distToRing < ringThresh && distToRing < bestDist) {
                    bestDist = distToRing;
                    hitAxis = i;
                    outStartPoint = hitPt;
                }
            }
        }
    }

    return hitAxis;
}

void ViewportWidget::DrawGizmo()
{
    if (m_GizmoMode == GizmoMode::None || !m_SelectedEntity) return;

    auto& transform = m_SelectedEntity.GetComponent<Heron::TransformComponent>();
    glm::vec3 objPos(transform.Translation[0], transform.Translation[1], transform.Translation[2]);

    bool isVulkan = Heron::RendererAPI::GetAPI() == Heron::RendererAPI::API::Vulkan;

    if (!isVulkan) {
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glLineWidth(3.0f);
    }

    if (isVulkan && m_VulkanSwapchain) {
        auto vkShader = std::static_pointer_cast<Heron::VulkanShader>(m_GizmoShader);
        vkShader->BuildPipeline(m_VulkanSwapchain->GetRenderPass(), m_GizmoLineVAO->GetVertexBuffers()[0]->GetLayout(), false, false, VK_PRIMITIVE_TOPOLOGY_LINE_LIST);
    }
    
    m_GizmoShader->Bind();
    
    if (!isVulkan) {
        m_GizmoShader->SetMat4("u_ViewProjection", m_Camera.GetViewProjection());
    }

    const float s = GetGizmoScale(objPos);
    const int highlightAxis = (m_ActiveGizmoAxis != -1) ? m_ActiveGizmoAxis : m_HoveredGizmoAxis;

    auto axisColor = [&](int axis) -> glm::vec4 {
        if (highlightAxis == axis) return glm::vec4(0.98f, 0.80f, 0.08f, 1.0f); // Highlight yellow
        if (axis == 0) return glm::vec4(0.94f, 0.27f, 0.27f, 1.0f); // X Red
        if (axis == 1) return glm::vec4(0.13f, 0.77f, 0.37f, 1.0f); // Y Green
        if (axis == 2) return glm::vec4(0.23f, 0.51f, 0.96f, 1.0f); // Z Blue
        return glm::vec4(0.95f, 0.95f, 0.95f, 1.0f); // Center White
    };

    if (m_GizmoMode == GizmoMode::Translate) {
        const float shaftLen = s * 0.92f;
        const float coneLen  = s * 0.28f;

        // Shaft lines
        m_GizmoLineVAO->Bind();
        glm::mat4 rotX(1.0f);
        glm::mat4 rotY = glm::rotate(glm::mat4(1.0f), glm::radians(90.0f), glm::vec3(0,0,1));
        glm::mat4 rotZ = glm::rotate(glm::mat4(1.0f), glm::radians(-90.0f), glm::vec3(0,1,0));
        glm::mat4 rots[3] = { rotX, rotY, rotZ };
        glm::vec3 dirs[3] = { glm::vec3(1,0,0), glm::vec3(0,1,0), glm::vec3(0,0,1) };

        for (int i = 0; i < 3; ++i) {
            glm::mat4 model = glm::translate(glm::mat4(1.0f), objPos) * rots[i] * glm::scale(glm::mat4(1.0f), glm::vec3(shaftLen));
            m_GizmoShader->SetMat4("u_Model", model);
            m_GizmoShader->SetFloat4("u_Color", axisColor(i));
            Heron::RenderCommand::DrawLines(m_GizmoLineVAO);
        }

        // Solid 3D cone arrowheads (OpenGL)
        if (!isVulkan && m_GizmoConeVAO) {
            m_GizmoConeVAO->Bind();
            for (int i = 0; i < 3; ++i) {
                glm::mat4 model = glm::translate(glm::mat4(1.0f), objPos + dirs[i] * shaftLen)
                                * rots[i]
                                * glm::scale(glm::mat4(1.0f), glm::vec3(coneLen));
                m_GizmoShader->SetMat4("u_Model", model);
                m_GizmoShader->SetFloat4("u_Color", axisColor(i));
                Heron::RenderCommand::DrawIndexed(m_GizmoConeVAO);
            }
        }
    }
    else if (m_GizmoMode == GizmoMode::Scale) {
        const float shaftLen = s * 0.92f;
        const float tipSize  = s * 0.16f;
        const float centerSize = s * 0.22f;

        glm::mat4 rotX(1.0f);
        glm::mat4 rotY = glm::rotate(glm::mat4(1.0f), glm::radians(90.0f), glm::vec3(0,0,1));
        glm::mat4 rotZ = glm::rotate(glm::mat4(1.0f), glm::radians(-90.0f), glm::vec3(0,1,0));
        glm::mat4 rots[3] = { rotX, rotY, rotZ };
        glm::vec3 dirs[3] = { glm::vec3(1,0,0), glm::vec3(0,1,0), glm::vec3(0,0,1) };

        // Shaft lines
        m_GizmoLineVAO->Bind();
        for (int i = 0; i < 3; ++i) {
            glm::mat4 model = glm::translate(glm::mat4(1.0f), objPos) * rots[i] * glm::scale(glm::mat4(1.0f), glm::vec3(shaftLen));
            m_GizmoShader->SetMat4("u_Model", model);
            m_GizmoShader->SetFloat4("u_Color", axisColor(i));
            Heron::RenderCommand::DrawLines(m_GizmoLineVAO);
        }

        // Axis end cubes + Center uniform scale cube (OpenGL)
        if (!isVulkan && m_GizmoCubeVAO) {
            m_GizmoCubeVAO->Bind();
            for (int i = 0; i < 3; ++i) {
                glm::mat4 model = glm::translate(glm::mat4(1.0f), objPos + dirs[i] * shaftLen)
                                * glm::scale(glm::mat4(1.0f), glm::vec3(tipSize));
                m_GizmoShader->SetMat4("u_Model", model);
                m_GizmoShader->SetFloat4("u_Color", axisColor(i));
                Heron::RenderCommand::DrawIndexed(m_GizmoCubeVAO);
            }

            // Center uniform cube
            glm::mat4 centerModel = glm::translate(glm::mat4(1.0f), objPos) * glm::scale(glm::mat4(1.0f), glm::vec3(centerSize));
            m_GizmoShader->SetMat4("u_Model", centerModel);
            m_GizmoShader->SetFloat4("u_Color", axisColor(3));
            Heron::RenderCommand::DrawIndexed(m_GizmoCubeVAO);
        }
    }
    else if (m_GizmoMode == GizmoMode::Rotate) {
        m_GizmoCircleVAO->Bind();
        const float radius = s * 0.85f;

        // X Ring (Red)
        glm::mat4 modelX = glm::translate(glm::mat4(1.0f), objPos) * glm::rotate(glm::mat4(1.0f), glm::radians(90.0f), glm::vec3(0,1,0)) * glm::scale(glm::mat4(1.0f), glm::vec3(radius));
        m_GizmoShader->SetMat4("u_Model", modelX);
        m_GizmoShader->SetFloat4("u_Color", axisColor(0));
        Heron::RenderCommand::DrawLines(m_GizmoCircleVAO);

        // Y Ring (Green)
        glm::mat4 modelY = glm::translate(glm::mat4(1.0f), objPos) * glm::rotate(glm::mat4(1.0f), glm::radians(90.0f), glm::vec3(1,0,0)) * glm::scale(glm::mat4(1.0f), glm::vec3(radius));
        m_GizmoShader->SetMat4("u_Model", modelY);
        m_GizmoShader->SetFloat4("u_Color", axisColor(1));
        Heron::RenderCommand::DrawLines(m_GizmoCircleVAO);

        // Z Ring (Blue)
        glm::mat4 modelZ = glm::translate(glm::mat4(1.0f), objPos) * glm::scale(glm::mat4(1.0f), glm::vec3(radius));
        m_GizmoShader->SetMat4("u_Model", modelZ);
        m_GizmoShader->SetFloat4("u_Color", axisColor(2));
        Heron::RenderCommand::DrawLines(m_GizmoCircleVAO);
    }

    if (!isVulkan) {
        glEnable(GL_CULL_FACE);
        glEnable(GL_DEPTH_TEST);
        glLineWidth(1.0f);
    }
}

void ViewportWidget::DrawColliderWireframe()
{
    if (!m_GizmoShader || !m_SelectedEntity) return;
    if (Heron::RendererAPI::GetAPI() == Heron::RendererAPI::API::Vulkan) return;

    const bool hasBox = m_SelectedEntity.HasComponent<Heron::BoxCollider3DComponent>();
    const bool hasSphere = m_SelectedEntity.HasComponent<Heron::SphereCollider3DComponent>();
    const bool hasCapsule = m_SelectedEntity.HasComponent<Heron::CapsuleCollider3DComponent>();
    if (!hasBox && !hasSphere && !hasCapsule) return;

    auto& tr = m_SelectedEntity.GetComponent<Heron::TransformComponent>();
    glm::mat4 world = m_SelectedEntity.GetWorldTransform();

    glm::vec3 pos = glm::vec3(world[3]);
    glm::mat4 rot = glm::rotate(glm::mat4(1.0f), tr.Rotation[2], glm::vec3(0,0,1))
                  * glm::rotate(glm::mat4(1.0f), tr.Rotation[1], glm::vec3(0,1,0))
                  * glm::rotate(glm::mat4(1.0f), tr.Rotation[0], glm::vec3(1,0,0));
    glm::mat4 baseXform = glm::translate(glm::mat4(1.0f), pos) * rot;

    glDisable(GL_CULL_FACE);
    glLineWidth(2.0f);
    m_GizmoShader->Bind();
    m_GizmoShader->SetMat4("u_ViewProjection", m_Camera.GetViewProjection());

    auto colliderColor = [](bool isTrigger) {
        return isTrigger ? glm::vec4(0.20f, 0.85f, 0.98f, 1.0f) : glm::vec4(0.25f, 0.95f, 0.45f, 1.0f);
    };

    if (hasBox && m_ColliderBoxVAO) {
        auto& bc = m_SelectedEntity.GetComponent<Heron::BoxCollider3DComponent>();
        glm::vec3 hs(
            std::max(0.001f, std::abs(bc.HalfSize[0] * tr.Scale[0])),
            std::max(0.001f, std::abs(bc.HalfSize[1] * tr.Scale[1])),
            std::max(0.001f, std::abs(bc.HalfSize[2] * tr.Scale[2]))
        );
        m_ColliderBoxVAO->Bind();
        m_GizmoShader->SetMat4("u_Model", baseXform * glm::scale(glm::mat4(1.0f), hs));
        m_GizmoShader->SetFloat4("u_Color", colliderColor(bc.IsTrigger));
        Heron::RenderCommand::DrawLines(m_ColliderBoxVAO);
    }

    if (hasSphere && m_GizmoCircleVAO) {
        auto& sc = m_SelectedEntity.GetComponent<Heron::SphereCollider3DComponent>();
        float maxScale = std::max({ std::abs(tr.Scale[0]), std::abs(tr.Scale[1]), std::abs(tr.Scale[2]) });
        float r = std::max(0.001f, sc.Radius * maxScale);
        m_GizmoCircleVAO->Bind();
        m_GizmoShader->SetFloat4("u_Color", colliderColor(sc.IsTrigger));
        glm::mat4 sMat = glm::scale(glm::mat4(1.0f), glm::vec3(r));
        m_GizmoShader->SetMat4("u_Model", baseXform * sMat);
        Heron::RenderCommand::DrawLines(m_GizmoCircleVAO);
        m_GizmoShader->SetMat4("u_Model", baseXform * glm::rotate(glm::mat4(1.0f), glm::radians(90.0f), glm::vec3(0,1,0)) * sMat);
        Heron::RenderCommand::DrawLines(m_GizmoCircleVAO);
        m_GizmoShader->SetMat4("u_Model", baseXform * glm::rotate(glm::mat4(1.0f), glm::radians(90.0f), glm::vec3(1,0,0)) * sMat);
        Heron::RenderCommand::DrawLines(m_GizmoCircleVAO);
    }

    if (hasCapsule && m_GizmoCircleVAO && m_GizmoLineVAO) {
        auto& cc = m_SelectedEntity.GetComponent<Heron::CapsuleCollider3DComponent>();
        float radialScale = std::max(std::abs(tr.Scale[0]), std::abs(tr.Scale[2]));
        float r = std::max(0.001f, cc.Radius * radialScale);
        float halfH = std::max(0.001f, (cc.Height * 0.5f) * std::abs(tr.Scale[1]) - r);
        m_GizmoShader->SetFloat4("u_Color", colliderColor(cc.IsTrigger));

        m_GizmoCircleVAO->Bind();
        for (float yOff : { -halfH, halfH }) {
            glm::mat4 ringBase = baseXform * glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, yOff, 0.0f)) * glm::scale(glm::mat4(1.0f), glm::vec3(r));
            m_GizmoShader->SetMat4("u_Model", ringBase * glm::rotate(glm::mat4(1.0f), glm::radians(90.0f), glm::vec3(1,0,0)));
            Heron::RenderCommand::DrawLines(m_GizmoCircleVAO);
            m_GizmoShader->SetMat4("u_Model", ringBase);
            Heron::RenderCommand::DrawLines(m_GizmoCircleVAO);
            m_GizmoShader->SetMat4("u_Model", ringBase * glm::rotate(glm::mat4(1.0f), glm::radians(90.0f), glm::vec3(0,1,0)));
            Heron::RenderCommand::DrawLines(m_GizmoCircleVAO);
        }

        m_GizmoLineVAO->Bind();
        glm::vec3 offsets[4] = { {r, -halfH, 0}, {-r, -halfH, 0}, {0, -halfH, r}, {0, -halfH, -r} };
        for (const auto& off : offsets) {
            glm::mat4 lMat = baseXform * glm::translate(glm::mat4(1.0f), off)
                           * glm::rotate(glm::mat4(1.0f), glm::radians(90.0f), glm::vec3(0,0,1))
                           * glm::scale(glm::mat4(1.0f), glm::vec3(halfH * 2.0f, 1.0f, 1.0f));
            m_GizmoShader->SetMat4("u_Model", lMat);
            Heron::RenderCommand::DrawLines(m_GizmoLineVAO);
        }
    }

    glEnable(GL_CULL_FACE);
    glLineWidth(1.0f);
}
