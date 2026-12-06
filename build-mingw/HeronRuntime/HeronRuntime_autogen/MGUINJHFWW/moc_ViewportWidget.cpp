/****************************************************************************
** Meta object code from reading C++ file 'ViewportWidget.h'
**
** Created by: The Qt Meta Object Compiler version 69 (Qt 6.12.1)
**
** WARNING! All changes made in this file will be lost!
*****************************************************************************/

#include "../../../../HeronEditor/src/ViewportWidget.h"
#include <QtCore/qmetatype.h>

#include <QtCore/qtmochelpers.h>

#include <memory>


#include <QtCore/qxptype_traits.h>
#if !defined(Q_MOC_OUTPUT_REVISION)
#error "The header file 'ViewportWidget.h' doesn't include <QObject>."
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
struct qt_meta_tag_ZN14ViewportWidgetE_t {};
} // unnamed namespace

template <> constexpr inline auto ViewportWidget::qt_create_metaobjectdata<qt_meta_tag_ZN14ViewportWidgetE_t>()
{
    namespace QMC = QtMocConstants;
    QtMocHelpers::StringRefStorage qt_stringData {
        "ViewportWidget",
        "EntitySpawned",
        "",
        "EntitySelected",
        "Heron::Entity",
        "entity",
        "SceneChanged",
        "Heron::Scene*",
        "newScene",
        "PropertiesChanged",
        "TransformCommitted",
        "glm::vec3",
        "oldPos",
        "oldRot",
        "oldScale",
        "newPos",
        "newRot",
        "newScale",
        "SceneFileDropped",
        "filePath",
        "GizmoModeChanged",
        "GizmoMode",
        "mode",
        "SetSelectedEntity",
        "updateGameLoop",
        "spawnCube",
        "spawnPlane",
        "spawnCylinder"
    };

    QtMocHelpers::UintData qt_methods {
        // Signal 'EntitySpawned'
        QtMocHelpers::SignalData<void()>(1, 2, QMC::AccessPublic, QMetaType::Void),
        // Signal 'EntitySelected'
        QtMocHelpers::SignalData<void(Heron::Entity)>(3, 2, QMC::AccessPublic, QMetaType::Void, {{
            { 0x80000000 | 4, 5 },
        }}),
        // Signal 'SceneChanged'
        QtMocHelpers::SignalData<void(Heron::Scene *)>(6, 2, QMC::AccessPublic, QMetaType::Void, {{
            { 0x80000000 | 7, 8 },
        }}),
        // Signal 'PropertiesChanged'
        QtMocHelpers::SignalData<void()>(9, 2, QMC::AccessPublic, QMetaType::Void),
        // Signal 'TransformCommitted'
        QtMocHelpers::SignalData<void(Heron::Entity, glm::vec3, glm::vec3, glm::vec3, glm::vec3, glm::vec3, glm::vec3)>(10, 2, QMC::AccessPublic, QMetaType::Void, {{
            { 0x80000000 | 4, 5 }, { 0x80000000 | 11, 12 }, { 0x80000000 | 11, 13 }, { 0x80000000 | 11, 14 },
            { 0x80000000 | 11, 15 }, { 0x80000000 | 11, 16 }, { 0x80000000 | 11, 17 },
        }}),
        // Signal 'SceneFileDropped'
        QtMocHelpers::SignalData<void(const QString &)>(18, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 19 },
        }}),
        // Signal 'GizmoModeChanged'
        QtMocHelpers::SignalData<void(enum GizmoMode)>(20, 2, QMC::AccessPublic, QMetaType::Void, {{
            { 0x80000000 | 21, 22 },
        }}),
        // Slot 'SetSelectedEntity'
        QtMocHelpers::SlotData<void(Heron::Entity)>(23, 2, QMC::AccessPublic, QMetaType::Void, {{
            { 0x80000000 | 4, 5 },
        }}),
        // Slot 'updateGameLoop'
        QtMocHelpers::SlotData<void()>(24, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'spawnCube'
        QtMocHelpers::SlotData<void()>(25, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'spawnPlane'
        QtMocHelpers::SlotData<void()>(26, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'spawnCylinder'
        QtMocHelpers::SlotData<void()>(27, 2, QMC::AccessPrivate, QMetaType::Void),
    };
    QtMocHelpers::UintData qt_properties {
    };
    QtMocHelpers::UintData qt_enums {
    };
    return QtMocHelpers::metaObjectData<ViewportWidget, qt_meta_tag_ZN14ViewportWidgetE_t>(QMC::MetaObjectFlag{}, qt_stringData,
            qt_methods, qt_properties, qt_enums);
}
Q_CONSTINIT const QMetaObject ViewportWidget::staticMetaObject = { {
    QMetaObject::SuperData::link<QOpenGLWidget::staticMetaObject>(),
    qt_staticMetaObjectStaticContent<qt_meta_tag_ZN14ViewportWidgetE_t>.stringdata,
    qt_staticMetaObjectStaticContent<qt_meta_tag_ZN14ViewportWidgetE_t>.data,
    qt_static_metacall,
    nullptr,
    qt_staticMetaObjectRelocatingContent<qt_meta_tag_ZN14ViewportWidgetE_t>.metaTypes,
    nullptr
} };

void ViewportWidget::qt_static_metacall(QObject *_o, QMetaObject::Call _c, int _id, void **_a)
{
    auto *_t = static_cast<ViewportWidget *>(_o);
    if (_c == QMetaObject::InvokeMetaMethod) {
        switch (_id) {
        case 0: _t->EntitySpawned(); break;
        case 1: _t->EntitySelected((*reinterpret_cast<std::add_pointer_t<Heron::Entity>>(_a[1]))); break;
        case 2: _t->SceneChanged((*reinterpret_cast<std::add_pointer_t<Heron::Scene*>>(_a[1]))); break;
        case 3: _t->PropertiesChanged(); break;
        case 4: _t->TransformCommitted((*reinterpret_cast<std::add_pointer_t<Heron::Entity>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<glm::vec3>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<glm::vec3>>(_a[3])),(*reinterpret_cast<std::add_pointer_t<glm::vec3>>(_a[4])),(*reinterpret_cast<std::add_pointer_t<glm::vec3>>(_a[5])),(*reinterpret_cast<std::add_pointer_t<glm::vec3>>(_a[6])),(*reinterpret_cast<std::add_pointer_t<glm::vec3>>(_a[7]))); break;
        case 5: _t->SceneFileDropped((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1]))); break;
        case 6: _t->GizmoModeChanged((*reinterpret_cast<std::add_pointer_t<enum GizmoMode>>(_a[1]))); break;
        case 7: _t->SetSelectedEntity((*reinterpret_cast<std::add_pointer_t<Heron::Entity>>(_a[1]))); break;
        case 8: _t->updateGameLoop(); break;
        case 9: _t->spawnCube(); break;
        case 10: _t->spawnPlane(); break;
        case 11: _t->spawnCylinder(); break;
        default: ;
        }
    }
    if (_c == QMetaObject::IndexOfMethod) {
        if (QtMocHelpers::indexOfMethod<void (ViewportWidget::*)()>(_a, &ViewportWidget::EntitySpawned, 0))
            return;
        if (QtMocHelpers::indexOfMethod<void (ViewportWidget::*)(Heron::Entity )>(_a, &ViewportWidget::EntitySelected, 1))
            return;
        if (QtMocHelpers::indexOfMethod<void (ViewportWidget::*)(Heron::Scene * )>(_a, &ViewportWidget::SceneChanged, 2))
            return;
        if (QtMocHelpers::indexOfMethod<void (ViewportWidget::*)()>(_a, &ViewportWidget::PropertiesChanged, 3))
            return;
        if (QtMocHelpers::indexOfMethod<void (ViewportWidget::*)(Heron::Entity , glm::vec3 , glm::vec3 , glm::vec3 , glm::vec3 , glm::vec3 , glm::vec3 )>(_a, &ViewportWidget::TransformCommitted, 4))
            return;
        if (QtMocHelpers::indexOfMethod<void (ViewportWidget::*)(const QString & )>(_a, &ViewportWidget::SceneFileDropped, 5))
            return;
        if (QtMocHelpers::indexOfMethod<void (ViewportWidget::*)(GizmoMode )>(_a, &ViewportWidget::GizmoModeChanged, 6))
            return;
    }
}

const QMetaObject *ViewportWidget::metaObject() const
{
    return QObject::d_ptr->metaObject ? QObject::d_ptr->dynamicMetaObject() : &staticMetaObject;
}

void *ViewportWidget::qt_metacast(const char *_clname)
{
    if (!_clname) return nullptr;
    if (!strcmp(_clname, qt_staticMetaObjectStaticContent<qt_meta_tag_ZN14ViewportWidgetE_t>.strings))
        return static_cast<void*>(this);
    return QOpenGLWidget::qt_metacast(_clname);
}

int ViewportWidget::qt_metacall(QMetaObject::Call _c, int _id, void **_a)
{
    _id = QOpenGLWidget::qt_metacall(_c, _id, _a);
    if (_id < 0)
        return _id;
    if (_c == QMetaObject::InvokeMetaMethod) {
        if (_id < 12)
            qt_static_metacall(this, _c, _id, _a);
        _id -= 12;
    }
    if (_c == QMetaObject::RegisterMethodArgumentMetaType) {
        if (_id < 12)
            *reinterpret_cast<QMetaType *>(_a[0]) = QMetaType();
        _id -= 12;
    }
    return _id;
}

// SIGNAL 0
void ViewportWidget::EntitySpawned()
{
    QMetaObject::activate(this, &staticMetaObject, 0, nullptr);
}

// SIGNAL 1
void ViewportWidget::EntitySelected(Heron::Entity _t1)
{
    QMetaObject::activate<void>(this, &staticMetaObject, 1, nullptr, _t1);
}

// SIGNAL 2
void ViewportWidget::SceneChanged(Heron::Scene * _t1)
{
    QMetaObject::activate<void>(this, &staticMetaObject, 2, nullptr, _t1);
}

// SIGNAL 3
void ViewportWidget::PropertiesChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 3, nullptr);
}

// SIGNAL 4
void ViewportWidget::TransformCommitted(Heron::Entity _t1, glm::vec3 _t2, glm::vec3 _t3, glm::vec3 _t4, glm::vec3 _t5, glm::vec3 _t6, glm::vec3 _t7)
{
    QMetaObject::activate<void>(this, &staticMetaObject, 4, nullptr, _t1, _t2, _t3, _t4, _t5, _t6, _t7);
}

// SIGNAL 5
void ViewportWidget::SceneFileDropped(const QString & _t1)
{
    QMetaObject::activate<void>(this, &staticMetaObject, 5, nullptr, _t1);
}

// SIGNAL 6
void ViewportWidget::GizmoModeChanged(GizmoMode _t1)
{
    QMetaObject::activate<void>(this, &staticMetaObject, 6, nullptr, _t1);
}
QT_WARNING_POP
