#pragma once
#include <QString>
#include <QtMath>

// Масштаб интерфейса Tessera.
//
// Масштаб вывода (wl_output scale, в том числе дробный) Qt уже учёл: размеры
// окна и Screen.pixelDensity приходят в логических пикселях. Поэтому база
// равна 1 на любом разрешении, а сверху — мягкая поправка на плотность:
// 15,6" 1080p без масштаба (~141 логических dpi) получает ~1,2, как 125 % в
// Windows, а 27" 1440p (~109 dpi) почти не меняется. Высота экрана только
// ограничивает масштаб, чтобы Пуск и панели помещались на 768 строках.
namespace UiScale {

// Плотность, ниже/выше которой данным EDID не верим (виртуальные машины,
// проекторы и «0 мм» дают бессмыслицу).
constexpr double kMinDpi = 60.0;
constexpr double kMaxDpi = 320.0;
constexpr double kReferenceDpi = 96.0;
constexpr double kReferenceHeight = 768.0;

inline double roundStep(double v)
{
    return qRound(v * 20.0) / 20.0; // шаг 5 %
}

// Автоматический масштаб по логической плотности и логической высоте экрана.
inline double automatic(double logicalDpi, double logicalHeight)
{
    double density = 1.0;
    if (logicalDpi >= kMinDpi && logicalDpi <= kMaxDpi)
        density = qBound(0.9, qSqrt(logicalDpi / kReferenceDpi), 1.5);
    const double height = logicalHeight > 0 ? logicalHeight : 1080.0;
    const double fit = qMax(0.75, height / kReferenceHeight);
    return roundStep(qMin(density, fit));
}

// Ручной выбор из настроек: "auto" (или пусто) либо проценты ("110").
inline double resolve(const QString &setting, double logicalDpi, double logicalHeight)
{
    bool ok = false;
    const double percent = setting.trimmed().toDouble(&ok);
    if (ok && percent > 0)
        return roundStep(qBound(0.75, percent / 100.0, 2.0));
    return automatic(logicalDpi, logicalHeight);
}

} // namespace UiScale
