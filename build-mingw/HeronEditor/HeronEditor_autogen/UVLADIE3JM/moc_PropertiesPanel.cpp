/****************************************************************************
** Meta object code from reading C++ file 'PropertiesPanel.h'
**
** Created by: The Qt Meta Object Compiler version 69 (Qt 6.12.1)
**
** WARNING! All changes made in this file will be lost!
*****************************************************************************/

#include "../../../../HeronEditor/src/PropertiesPanel.h"
#include <QtGui/qtextcursor.h>
#include <QtCore/qmetatype.h>

#include <QtCore/qtmochelpers.h>

#include <memory>


#include <QtCore/qxptype_traits.h>
#if !defined(Q_MOC_OUTPUT_REVISION)
#error "The header file 'PropertiesPanel.h' doesn't include <QObject>."
#elif Q_MOC_OUTPUT_REVISION != 69
#error "This file was generated using the moc from 6.12.1. It"
#error "cannot be used with the include files from this version of Qt."
#error "(The moc has changed too much.)"
#endif

#ifndef Q_CONSTINIT
#define Q_CONSTINIT
#endif

QT_WARNING_PUSH
QT_WARNING_DISABLE_DEPRECATED
QT_WARNING_DISABLE_GCC("-Wuseless-cast")
namespace {
struct qt_meta_tag_ZN15PropertiesPanelE_t {};
} // unnamed namespace

template <> constexpr inline auto PropertiesPanel::qt_create_metaobjectdata<qt_meta_tag_ZN15PropertiesPanelE_t>()
{
    namespace QMC = QtMocConstants;
    QtMocHelpers::StringRefStorage qt_stringData {
        "PropertiesPanel",
        "PropertiesChanged",
        "",
        "TerrainEditorRequested",
        "Heron::Entity",
        "entity",
        "OnTagChanged",
        "text",
        "OnTransformChanged",
        "OnFixedRotationChanged",
        "OnAddRigidBodyComponent",
        "OnAddBoxColliderComponent",
        "OnAddSphereColliderComponent",
        "OnAddCapsuleColliderComponent",
        "OnSphereColliderChanged",
        "OnCapsuleColliderChanged",
        "OnAddScriptComponent",
        "OnAddCameraComponent",
        "OnCameraChanged",
        "OnMeshColorClicked",
        "OnMeshTextureClicked",
        "OnMeshTypeChanged",
        "index",
        "OnMeshModelClicked",
        "OnAddLightComponent",
        "OnLightColorClicked",
        "OnLightIntensityChanged",
        "OnAddSkyboxComponent",
        "OnSkyboxTextureClicked",
        "faceIndex",
        "OnAddAudioComponent",
        "OnAudioAddTrack",
        "OnAudioRemoveTrack",
        "OnAudioPlayChanged",
        "state",
        "OnAudioShuffleChanged",
        "OnAudioLoopChanged",
        "OnAudioSettingsChanged",
        "OnAudioPreviewPlay",
        "OnAudioPreviewStop",
        "OnAddLuaScriptComponent",
        "OnLuaSelectScriptClicked",
        "OnLuaNewScriptClicked",
        "OnLuaEnabledChanged",
        "OnAddTerrainComponent",
        "OnTerrainHeightmapClicked",
        "OnTerrainTextureClicked",
        "OnTerrainValuesChanged",
        "OnAddUIWidgetComponent",
        "OnUIWidgetChanged",
        "OnUIWidgetColorClicked",
        "OnAddEnvironmentComponent",
        "OnEnvironmentChanged",
        "OnEnvironmentAmbientColorClicked",
        "OnEnvironmentFogColorClicked",
        "OnAddParticleEmitterComponent",
        "OnParticleEmitterChanged",
        "OnParticleStartColorClicked",
        "OnParticleEndColorClicked",
        "OnParticleBurstClicked"
    };

    QtMocHelpers::UintData qt_methods {
        // Signal 'PropertiesChanged'
        QtMocHelpers::SignalData<void()>(1, 2, QMC::AccessPublic, QMetaType::Void),
        // Signal 'TerrainEditorRequested'
        QtMocHelpers::SignalData<void(Heron::Entity)>(3, 2, QMC::AccessPublic, QMetaType::Void, {{
            { 0x80000000 | 4, 5 },
        }}),
        // Slot 'OnTagChanged'
        QtMocHelpers::SlotData<void(const QString &)>(6, 2, QMC::AccessPrivate, QMetaType::Void, {{
            { QMetaType::QString, 7 },
        }}),
        // Slot 'OnTransformChanged'
        QtMocHelpers::SlotData<void()>(8, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnFixedRotationChanged'
        QtMocHelpers::SlotData<void()>(9, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnAddRigidBodyComponent'
        QtMocHelpers::SlotData<void()>(10, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnAddBoxColliderComponent'
        QtMocHelpers::SlotData<void()>(11, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnAddSphereColliderComponent'
        QtMocHelpers::SlotData<void()>(12, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnAddCapsuleColliderComponent'
        QtMocHelpers::SlotData<void()>(13, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnSphereColliderChanged'
        QtMocHelpers::SlotData<void()>(14, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnCapsuleColliderChanged'
        QtMocHelpers::SlotData<void()>(15, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnAddScriptComponent'
        QtMocHelpers::SlotData<void()>(16, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnAddCameraComponent'
        QtMocHelpers::SlotData<void()>(17, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnCameraChanged'
        QtMocHelpers::SlotData<void()>(18, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnMeshColorClicked'
        QtMocHelpers::SlotData<void()>(19, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnMeshTextureClicked'
        QtMocHelpers::SlotData<void()>(20, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnMeshTypeChanged'
        QtMocHelpers::SlotData<void(int)>(21, 2, QMC::AccessPrivate, QMetaType::Void, {{
            { QMetaType::Int, 22 },
        }}),
        // Slot 'OnMeshModelClicked'
        QtMocHelpers::SlotData<void()>(23, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnAddLightComponent'
        QtMocHelpers::SlotData<void()>(24, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnLightColorClicked'
        QtMocHelpers::SlotData<void()>(25, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnLightIntensityChanged'
        QtMocHelpers::SlotData<void()>(26, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnAddSkyboxComponent'
        QtMocHelpers::SlotData<void()>(27, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnSkyboxTextureClicked'
        QtMocHelpers::SlotData<void(int)>(28, 2, QMC::AccessPrivate, QMetaType::Void, {{
            { QMetaType::Int, 29 },
        }}),
        // Slot 'OnAddAudioComponent'
        QtMocHelpers::SlotData<void()>(30, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnAudioAddTrack'
        QtMocHelpers::SlotData<void()>(31, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnAudioRemoveTrack'
        QtMocHelpers::SlotData<void(int)>(32, 2, QMC::AccessPrivate, QMetaType::Void, {{
            { QMetaType::Int, 22 },
        }}),
        // Slot 'OnAudioPlayChanged'
        QtMocHelpers::SlotData<void(int)>(33, 2, QMC::AccessPrivate, QMetaType::Void, {{
            { QMetaType::Int, 34 },
        }}),
        // Slot 'OnAudioShuffleChanged'
        QtMocHelpers::SlotData<void(int)>(35, 2, QMC::AccessPrivate, QMetaType::Void, {{
            { QMetaType::Int, 34 },
        }}),
        // Slot 'OnAudioLoopChanged'
        QtMocHelpers::SlotData<void(int)>(36, 2, QMC::AccessPrivate, QMetaType::Void, {{
            { QMetaType::Int, 34 },
        }}),
        // Slot 'OnAudioSettingsChanged'
        QtMocHelpers::SlotData<void()>(37, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnAudioPreviewPlay'
        QtMocHelpers::SlotData<void()>(38, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnAudioPreviewStop'
        QtMocHelpers::SlotData<void()>(39, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnAddLuaScriptComponent'
        QtMocHelpers::SlotData<void()>(40, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnLuaSelectScriptClicked'
        QtMocHelpers::SlotData<void()>(41, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnLuaNewScriptClicked'
        QtMocHelpers::SlotData<void()>(42, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnLuaEnabledChanged'
        QtMocHelpers::SlotData<void(int)>(43, 2, QMC::AccessPrivate, QMetaType::Void, {{
            { QMetaType::Int, 34 },
        }}),
        // Slot 'OnAddTerrainComponent'
        QtMocHelpers::SlotData<void()>(44, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnTerrainHeightmapClicked'
        QtMocHelpers::SlotData<void()>(45, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnTerrainTextureClicked'
        QtMocHelpers::SlotData<void()>(46, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnTerrainValuesChanged'
        QtMocHelpers::SlotData<void()>(47, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnAddUIWidgetComponent'
        QtMocHelpers::SlotData<void()>(48, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnUIWidgetChanged'
        QtMocHelpers::SlotData<void()>(49, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnUIWidgetColorClicked'
        QtMocHelpers::SlotData<void()>(50, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnAddEnvironmentComponent'
        QtMocHelpers::SlotData<void()>(51, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnEnvironmentChanged'
        QtMocHelpers::SlotData<void()>(52, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnEnvironmentAmbientColorClicked'
        QtMocHelpers::SlotData<void()>(53, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnEnvironmentFogColorClicked'
        QtMocHelpers::SlotData<void()>(54, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnAddParticleEmitterComponent'
        QtMocHelpers::SlotData<void()>(55, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnParticleEmitterChanged'
        QtMocHelpers::SlotData<void()>(56, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnParticleStartColorClicked'
        QtMocHelpers::SlotData<void()>(57, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnParticleEndColorClicked'
        QtMocHelpers::SlotData<void()>(58, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnParticleBurstClicked'
        QtMocHelpers::SlotData<void()>(59, 2, QMC::AccessPrivate, QMetaType::Void),
    };
    QtMocHelpers::UintData qt_properties {
    };
    QtMocHelpers::UintData qt_enums {
    };
    return QtMocHelpers::metaObjectData<PropertiesPanel, qt_meta_tag_ZN15PropertiesPanelE_t>(QMC::MetaObjectFlag{}, qt_stringData,
            qt_methods, qt_properties, qt_enums);
}
Q_CONSTINIT const QMetaObject PropertiesPanel::staticMetaObject = { {
    QMetaObject::SuperData::link<QDockWidget::staticMetaObject>(),
    qt_staticMetaObjectStaticContent<qt_meta_tag_ZN15PropertiesPanelE_t>.stringdata,
    qt_staticMetaObjectStaticContent<qt_meta_tag_ZN15PropertiesPanelE_t>.data,
    qt_static_metacall,
    nullptr,
    qt_staticMetaObjectRelocatingContent<qt_meta_tag_ZN15PropertiesPanelE_t>.metaTypes,
    nullptr
} };

void PropertiesPanel::qt_static_metacall(QObject *_o, QMetaObject::Call _c, int _id, void **_a)
{
    auto *_t = static_cast<PropertiesPanel *>(_o);
    if (_c == QMetaObject::InvokeMetaMethod) {
        switch (_id) {
        case 0: _t->PropertiesChanged(); break;
        case 1: _t->TerrainEditorRequested((*reinterpret_cast<std::add_pointer_t<Heron::Entity>>(_a[1]))); break;
        case 2: _t->OnTagChanged((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1]))); break;
        case 3: _t->OnTransformChanged(); break;
        case 4: _t->OnFixedRotationChanged(); break;
        case 5: _t->OnAddRigidBodyComponent(); break;
        case 6: _t->OnAddBoxColliderComponent(); break;
        case 7: _t->OnAddSphereColliderComponent(); break;
        case 8: _t->OnAddCapsuleColliderComponent(); break;
        case 9: _t->OnSphereColliderChanged(); break;
        case 10: _t->OnCapsuleColliderChanged(); break;
        case 11: _t->OnAddScriptComponent(); break;
        case 12: _t->OnAddCameraComponent(); break;
        case 13: _t->OnCameraChanged(); break;
        case 14: _t->OnMeshColorClicked(); break;
        case 15: _t->OnMeshTextureClicked(); break;
        case 16: _t->OnMeshTypeChanged((*reinterpret_cast<std::add_pointer_t<int>>(_a[1]))); break;
        case 17: _t->OnMeshModelClicked(); break;
        case 18: _t->OnAddLightComponent(); break;
        case 19: _t->OnLightColorClicked(); break;
        case 20: _t->OnLightIntensityChanged(); break;
        case 21: _t->OnAddSkyboxComponent(); break;
        case 22: _t->OnSkyboxTextureClicked((*reinterpret_cast<std::add_pointer_t<int>>(_a[1]))); break;
        case 23: _t->OnAddAudioComponent(); break;
        case 24: _t->OnAudioAddTrack(); break;
        case 25: _t->OnAudioRemoveTrack((*reinterpret_cast<std::add_pointer_t<int>>(_a[1]))); break;
        case 26: _t->OnAudioPlayChanged((*reinterpret_cast<std::add_pointer_t<int>>(_a[1]))); break;
        case 27: _t->OnAudioShuffleChanged((*reinterpret_cast<std::add_pointer_t<int>>(_a[1]))); break;
        case 28: _t->OnAudioLoopChanged((*reinterpret_cast<std::add_pointer_t<int>>(_a[1]))); break;
        case 29: _t->OnAudioSettingsChanged(); break;
        case 30: _t->OnAudioPreviewPlay(); break;
        case 31: _t->OnAudioPreviewStop(); break;
        case 32: _t->OnAddLuaScriptComponent(); break;
        case 33: _t->OnLuaSelectScriptClicked(); break;
        case 34: _t->OnLuaNewScriptClicked(); break;
        case 35: _t->OnLuaEnabledChanged((*reinterpret_cast<std::add_pointer_t<int>>(_a[1]))); break;
        case 36: _t->OnAddTerrainComponent(); break;
        case 37: _t->OnTerrainHeightmapClicked(); break;
        case 38: _t->OnTerrainTextureClicked(); break;
        case 39: _t->OnTerrainValuesChanged(); break;
        case 40: _t->OnAddUIWidgetComponent(); break;
        case 41: _t->OnUIWidgetChanged(); break;
        case 42: _t->OnUIWidgetColorClicked(); break;
        case 43: _t->OnAddEnvironmentComponent(); break;
        case 44: _t->OnEnvironmentChanged(); break;
        case 45: _t->OnEnvironmentAmbientColorClicked(); break;
        case 46: _t->OnEnvironmentFogColorClicked(); break;
        case 47: _t->OnAddParticleEmitterComponent(); break;
        case 48: _t->OnParticleEmitterChanged(); break;
        case 49: _t->OnParticleStartColorClicked(); break;
        case 50: _t->OnParticleEndColorClicked(); break;
        case 51: _t->OnParticleBurstClicked(); break;
        default: ;
        }
    }
    if (_c == QMetaObject::IndexOfMethod) {
        if (QtMocHelpers::indexOfMethod<void (PropertiesPanel::*)()>(_a, &PropertiesPanel::PropertiesChanged, 0))
            return;
        if (QtMocHelpers::indexOfMethod<void (PropertiesPanel::*)(Heron::Entity )>(_a, &PropertiesPanel::TerrainEditorRequested, 1))
            return;
    }
}

const QMetaObject *PropertiesPanel::metaObject() const
{
    return QObject::d_ptr->metaObject ? QObject::d_ptr->dynamicMetaObject() : &staticMetaObject;
}

void *PropertiesPanel::qt_metacast(const char *_clname)
{
    if (!_clname) return nullptr;
    if (!strcmp(_clname, qt_staticMetaObjectStaticContent<qt_meta_tag_ZN15PropertiesPanelE_t>.strings))
        return static_cast<void*>(this);
    return QDockWidget::qt_metacast(_clname);
}

int PropertiesPanel::qt_metacall(QMetaObject::Call _c, int _id, void **_a)
{
    _id = QDockWidget::qt_metacall(_c, _id, _a);
    if (_id < 0)
        return _id;
    if (_c == QMetaObject::InvokeMetaMethod) {
        if (_id < 52)
            qt_static_metacall(this, _c, _id, _a);
        _id -= 52;
    }
    if (_c == QMetaObject::RegisterMethodArgumentMetaType) {
        if (_id < 52)
            *reinterpret_cast<QMetaType *>(_a[0]) = QMetaType();
        _id -= 52;
    }
    return _id;
}

// SIGNAL 0
void PropertiesPanel::PropertiesChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 0, nullptr);
}

// SIGNAL 1
void PropertiesPanel::TerrainEditorRequested(Heron::Entity _t1)
{
    QMetaObject::activate<void>(this, &staticMetaObject, 1, nullptr, _t1);
}
QT_WARNING_POP
