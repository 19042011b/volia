# Аудит вбудованих функцій стабільного ядра / Stable-Core Built-in Function Audit

Дата перевірки / Audit date: 2026-12-13

Гілки / Branches:
- Приватна розробка / Private development: `19042011b/volia-privat`, `phase-1/self-hosted-compiler`
- Публічне ядро / Public core: `19042011b/volia`, `release/0.1-stable-core`

## Висновок / Summary

Реєстр вбудованих функцій у семантичному аналізаторі не є доказом того, що кожна функція реалізована у runtime. Публічне ядро вже містить значну частину базових операцій для чисел, тексту, списків, словників, логічних значень, перевірок і файлових операцій. Цей аудит не переносить експериментальні компоненти та не змінює публічну гілку `main`.

The semantic analyzer's built-in registry is not proof that every function is implemented by the runtime. The public core already contains a substantial set of basic operations for numbers, text, lists, dictionaries, booleans, assertions, and file operations. This audit does not transfer experimental components or modify the public `main` branch.

## 1. Підтверджені runtime-групи / Runtime groups present

Наведені нижче групи знайдено в публічному `src/volia_codegen_runtime.hpp`. Це статична перевірка реалізації, а не повний набір поведінкових тестів.

The following groups were found in public `src/volia_codegen_runtime.hpp`. This is a static implementation check, not a complete behavioral test suite.

- **Базові значення й виведення / Basic values and output:** `порожньо`, `null`, `друк`, `тип`, `логічне`, `перевірити`.
- **Числа / Numbers:** `абсолютне`, `абс`, `abs`, `степінь`, `pow`, `корінь`, `sqrt`, `округлити`, `round`, `підлога`, `floor`, `стеля`, `ceil`, `ціла_частина`, `знак_числа`, `мінімум`, `максимум`, `min`, `max`, `обмежити`, `випадкове_ціле`, `син`, `кос`, `тан`, `лог`, `експонента` та англомовні псевдоніми.
- **Перетворення й довжина / Conversion and length:** `текст`, `str`, `число`, `число_з`, `довжина`, `розмір`, `length`, `len`.
- **Списки / Lists:** `діапазон`, `range`, `перший`, `останній`, `перший_або`, `останній_або`, `елемент_або`, `зріз`, `додати_до_списку`, `додати`, `вставити_за_індексом`, `видалити_за_індексом`, `видалити_останній`, `очистити`, `обернути_список`, `відсортувати`, `сума`, `середнє`.
- **Словники / Dictionaries:** `містить_ключ`, `значення_або`, `ключі`, `значення`, `видалити_ключ`.
- **Текст / Text:** `обрізати`, `повторити_текст`, `розділити`, `склеїти_текст`, `починається_з`, `закінчується_на`, `містить_текст`, `позиція`, `замінити`, `замінити_текст`, `верхній_регістр`, `нижній_регістр`.
- **Файли й каталоги / Files and directories:** `прочитати_файл`, `записати_файл`, `дописати_файл`, `файл_існує`, `створити_папку`, `видалити`, `перейменувати`, `копіювати`, `перемістити`, `список_папки`, `інформація_файлу`, `помилка_файлу`.
- **Інструменти фронтенда / Frontend utility:** `лексеми`.

## 2. Функції, які не можна оголошувати готовими / Functions not to mark as ready

- `підключити` та `виконати_файл` мали спільний шлях завантаження модуля, але його поведінку не було покрито публічними тестами. Обидва імені вилучено з публічного runtime та семантичного реєстру до окремої перевірки контракту імпорту.
- `виконати_команду` — вилучено з публічного runtime та семантичного реєстру. Запуск довільних зовнішніх команд потребує окремого дизайну безпеки, обмежень і тестування; до стабільного ядра він не входить.

`підключити` and `виконати_файл` previously shared a module-loading path, but that behavior was not covered by public tests. Both names have been removed from the public runtime and semantic registry pending a separate import-contract review. `виконати_команду` has been removed from both the public runtime and registry. Arbitrary external command execution requires a separate security, restriction, and testing design and is not part of the stable core.

## 3. Виконані поведінкові перевірки / Completed behavioral tests

Публічний CTest-набір містить сім runtime-тестів, які компілюють і запускають згенерований C++:

- `volia_generated_cpp_runtime` — базовий runtime-сценарій;
- `volia_stable_builtins_runtime` — базові текстові й числові функції;
- `volia_stable_collections_runtime` — списки та словники;
- `volia_stable_text_numeric_extended_runtime` — розширені текстові, числові та математичні функції;
- `volia_stable_collection_mutation_runtime` — зміна списків і словників;
- `volia_stable_filesystem_runtime` — файлові й каталожні операції, включно з отриманням останньої файлової помилки.
- `volia_stable_core_helpers_runtime` — зрізи списків, універсальний пошук, перший/останній символ тексту та діапазони з додатним і від'ємним кроком.

Разом із шістьма frontend-тестами це становить 12 тестів CTest. GitHub Actions run `49087329835` успішно виконав усі 12 тестів на Ubuntu та Windows. Це підтверджує лише перевірені сценарії, а не повноту всього API.

The public CTest suite contains seven runtime tests that compile and execute generated C++:

- `volia_generated_cpp_runtime` — basic runtime scenario;
- `volia_stable_builtins_runtime` — basic text and numeric functions;
- `volia_stable_collections_runtime` — lists and dictionaries;
- `volia_stable_text_numeric_extended_runtime` — extended text, numeric, and mathematical functions;
- `volia_stable_collection_mutation_runtime` — list and dictionary mutation;
- `volia_stable_filesystem_runtime` — file and directory operations, including retrieval of the last filesystem error.
- `volia_stable_core_helpers_runtime` — list slices, generic containment, first/last text character, and ranges with positive and negative steps.

Together with six frontend tests, the suite contains 13 CTest tests. GitHub Actions run `49087329835` successfully passed all 12 tests on Ubuntu and Windows. This validates the covered scenarios only, not the completeness of the entire API.


Окремий тест `випадкове_ціле` поки не включено: виклик цієї функції в програмі smoke-тесту спричинив аварійне завершення frontend під час генерації C++ у CI на Ubuntu. Причину ще не встановлено; функцію не слід вважати поведінково перевіреною для публічного native codegen.

A separate `випадкове_ціле` test is not included yet: calling this function in a smoke-test program caused the frontend to terminate with a segmentation fault during C++ generation in Ubuntu CI. The cause has not yet been identified; the function must not be considered behaviorally validated for public native code generation.

## 4. Обмеження перевірки виключених функцій / Limits of excluded-function validation

Імена `підключити`, `виконати_файл` і `виконати_команду` вилучені з публічного реєстру вбудованих функцій. Негативні тести, які намагалися довести їх відхилення через `--check`, було прибрано: режим `--check` не є перевіркою доступності довільних імен функцій на runtime-рівні. Тому публічна документація не повинна стверджувати, що сам frontend гарантовано відхиляє кожен такий виклик.

The names `підключити`, `виконати_файл`, and `виконати_команду` have been removed from the public built-in registry. Negative tests that attempted to prove their rejection through `--check` were removed: `--check` does not validate the runtime availability of arbitrary function names. Public documentation must therefore not claim that the frontend itself rejects every such call.

## 5. Подальша робота / Remaining validation work

1. Розширити поведінкові тести граничних випадків Unicode, індексів, порожніх колекцій і помилкових аргументів.
2. Перевірити файлові сценарії на додаткових платформах і для помилкових шляхів.
3. Продовжити звірку реалізацій runtime із семантичним реєстром та документацією.
4. Не переносити Python → Volia converter, експериментальний Win64/PE backend або непідтверджені функції.

1. Expand behavioral tests for Unicode, index boundaries, empty collections, and invalid arguments.
2. Validate filesystem scenarios on additional platforms and with invalid paths.
3. Continue comparing runtime implementations with the semantic registry and documentation.
4. Do not transfer the Python → Volia converter, experimental Win64/PE backend, or unverified functions.

## 4. Межі аудиту / Audit limits

Цей документ фіксує статичне зіставлення реєстру та runtime. Він не заявляє про повну сумісність усіх псевдонімів, усіх платформних файлових сценаріїв або всіх граничних випадків. Наявність реалізації у runtime не замінює поведінковий тест.

This document records a static comparison of the registry and runtime. It does not claim full compatibility for every alias, platform-specific file scenario, or edge case. A runtime implementation does not replace behavioral testing.
