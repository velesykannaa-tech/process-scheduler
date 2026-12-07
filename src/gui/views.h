// views.h — вміст сторінок, що малюється через GDI+ у головному вікні:
//   AnimView  — покрокова анімація роботи планувальника;
//   GanttView — повна діаграма Ганта для вкладки «Результати»;
//   ChartView — стовпчикова діаграма порівняння алгоритмів.
// Дані беруться зі спільного стану app(); щоб перемалювати — InvalidateRect().
#pragma once

#include "gui_common.h"

// Назви показників для діаграми порівняння.
const std::vector<std::wstring>& chartMetricNames();

// Намалювати вміст будь-якого з трьох вікон у Graphics (використовується і для
// збереження скріншотів у PNG).
void paintAnim(Gdiplus::Graphics& g, int w, int h);
void paintGantt(Gdiplus::Graphics& g, int w, int h);
void paintChart(Gdiplus::Graphics& g, int w, int h);
