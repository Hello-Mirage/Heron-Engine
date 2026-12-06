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
        "OnTerrainValuesChanged"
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
        // Slot 'OnAddScriptComponent'
        QtMocHelpers::SlotData<void()>(12, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnAddCameraComponent'
        QtMocHelpers::SlotData<void()>(13, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnCameraChanged'
        QtMocHelpers::SlotData<void()>(14, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnMeshColorClicked'
        QtMocHelpers::SlotData<void()>(15, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnMeshTextureClicked'
        QtMocHelpers::SlotData<void()>(16, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnMeshTypeChanged'
        QtMocHelpers::SlotData<void(int)>(17, 2, QMC::AccessPrivate, QMetaType::Void, {{
            { QMetaType::Int, 18 },
        }}),
        // Slot 'OnMeshModelClicked'
        QtMocHelpers::SlotData<void()>(19, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnAddLightComponent'
        QtMocHelpers::SlotData<void()>(20, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnLightColorClicked'
        QtMocHelpers::SlotData<void()>(21, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnLightIntensityChanged'
        QtMocHelpers::SlotData<void()>(22, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnAddSkyboxComponent'
        QtMocHelpers::SlotData<void()>(23, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnSkyboxTextureClicked'
        QtMocHelpers::SlotData<void(int)>(24, 2, QMC::AccessPrivate, QMetaType::Void, {{
            { QMetaType::Int, 25 },
        }}),
        // Slot 'OnAddAudioComponent'
        QtMocHelpers::SlotData<void()>(26, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnAudioAddTrack'
        QtMocHelpers::SlotData<void()>(27, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnAudioRemoveTrack'
        QtMocHelpers::SlotData<void(int)>(28, 2, QMC::AccessPrivate, QMetaType::Void, {{
            { QMetaType::Int, 18 },
        }}),
        // Slot 'OnAudioPlayChanged'
        QtMocHelpers::SlotData<void(int)>(29, 2, QMC::AccessPrivate, QMetaType::Void, {{
            { QMetaType::Int, 30 },
        }}),
        // Slot 'OnAudioShuffleChanged'
        QtMocHelpers::SlotData<void(int)>(31, 2, QMC::AccessPrivate, QMetaType::Void, {{
            { QMetaType::Int, 30 },
        }}),
        // Slot 'OnAudioLoopChanged'
        QtMocHelpers::SlotData<void(int)>(32, 2, QMC::AccessPrivate, QMetaType::Void, {{
            { QMetaType::Int, 30 },
        }}),
        // Slot 'OnAudioSettingsChanged'
        QtMocHelpers::SlotData<void()>(33, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnAudioPreviewPlay'
        QtMocHelpers::SlotData<void()>(34, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnAudioPreviewStop'
        QtMocHelpers::SlotData<void()>(35, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnAddLuaScriptComponent'
        QtMocHelpers::SlotData<void()>(36, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnLuaSelectScriptClicked'
        QtMocHelpers::SlotData<void()>(37, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnLuaNewScriptClicked'
        QtMocHelpers::SlotData<void()>(38, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnLuaEnabledChanged'
        QtMocHelpers::SlotData<void(int)>(39, 2, QMC::AccessPrivate, QMetaType::Void, {{
            { QMetaType::Int, 30 },
        }}),
        // Slot 'OnAddTerrainComponent'
        QtMocHelpers::SlotData<void()>(40, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnTerrainHeightmapClicked'
        QtMocHelpers::SlotData<void()>(41, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnTerrainTextureClicked'
        QtMocHelpers::SlotData<void()>(42, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'OnTerrainValuesChanged'
        QtMocHelpers::SlotData<void()>(43, 2, QMC::AccessPrivate, QMetaType::Void),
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
        case 7: _t->OnAddScriptComponent(); break;
        case 8: _t->OnAddCameraComponent(); break;
        case 9: _t->OnCameraChanged(); break;
        case 10: _t->OnMeshColorClicked(); break;
        case 11: _t->OnMeshTextureClicked(); break;
        case 12: _t->OnMeshTypeChanged((*reinterpret_cast<std::add_pointer_t<int>>(_a[1]))); break;
        case 13: _t->OnMeshModelClicked(); break;
        case 14: _t->OnAddLightComponent(); break;
        case 15: _t->OnLightColorClicked(); break;
        case 16: _t->OnLightIntensityChanged(); break;
        case 17: _t->OnAddSkyboxComponent(); break;
        case 18: _t->OnSkyboxTextureClicked((*reinterpret_cast<std::add_pointer_t<int>>(_a[1]))); break;
        case 19: _t->OnAddAudioComponent(); break;
        case 20: _t->OnAudioAddTrack(); break;
        case 21: _t->OnAudioRemoveTrack((*reinterpret_cast<std::add_pointer_t<int>>(_a[1]))); break;
        case 22: _t->OnAudioPlayChanged((*reinterpret_cast<std::add_pointer_t<int>>(_a[1]))); break;
        case 23: _t->OnAudioShuffleChanged((*reinterpret_cast<std::add_pointer_t<int>>(_a[1]))); break;
        case 24: _t->OnAudioLoopChanged((*reinterpret_cast<std::add_pointer_t<int>>(_a[1]))); break;
        case 25: _t->OnAudioSettingsChanged(); break;
        case 26: _t->OnAudioPreviewPlay(); break;
        case 27: _t->OnAudioPreviewStop(); break;
        case 28: _t->OnAddLuaScriptComponent(); break;
        case 29: _t->OnLuaSelectScriptClicked(); break;
        case 30: _t->OnLuaNewScriptClicked(); break;
        case 31: _t->OnLuaEnabledChanged((*reinterpret_cast<std::add_pointer_t<int>>(_a[1]))); break;
        case 32: _t->OnAddTerrainComponent(); break;
        case 33: _t->OnTerrainHeightmapClicked(); break;
        case 34: _t->OnTerrainTextureClicked(); break;
        case 35: _t->OnTerrainValuesChanged(); break;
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
        if (_id < 36)
            qt_static_metacall(this, _c, _id, _a);
        _id -= 36;
    }
    if (_c == QMetaObject::RegisterMethodArgumentMetaType) {
        if (_id < 36)
            *reinterpret_cast<QMetaType *>(_a[0]) = QMetaType();
        _id -= 36;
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
