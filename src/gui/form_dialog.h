// form_dialog.h — просте модальне вікно-форма: кілька підписаних полів + «OK»/«Скасувати».
// Використовується для додавання/зміни процесу і параметрів випадкового набору.
#pragma once

#include "gui_common.h"

struct FormField {
    std::wstring label;   // підпис поля
    std::wstring value;   // початкове значення; після OK — введене користувачем
};

// Показати форму. Повертає true, якщо натиснуто «OK» (значення оновлено в fields).
bool runForm(HWND owner, const std::wstring& title, std::vector<FormField>& fields,
             const std::wstring& note = L"");
