#pragma once
#include <QJSEngine>
#include <QQmlEngine>

// Один экземпляр на процесс: C++ и QML видят один и тот же объект.
#define TESSERA_SINGLETON(T)                                                   \
    static T *instance() { static T *s = new T; return s; }                    \
    static T *create(QQmlEngine *, QJSEngine *)                                \
    {                                                                          \
        T *i = instance();                                                     \
        QJSEngine::setObjectOwnership(i, QJSEngine::CppOwnership);             \
        return i;                                                              \
    }
