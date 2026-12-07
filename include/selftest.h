// selftest.h — самоперевірка: прогнати приклад з конспекту через усі алгоритми
// і порівняти з числами, порахованими вручну (docs/01_teoriya.md, розділ 6).
#pragma once

#include <iostream>

// Повертає true, якщо всі алгоритми дали очікуваний результат.
// verbose = true — друкувати діаграми й таблиці для кожного алгоритму.
bool runSelfTest(bool verbose, std::ostream& out = std::cout);
