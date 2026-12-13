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

- `підключити` — присутня в семантичному реєстрі, але окремої реалізації в публічному native runtime не знайдено. Не включати до переліку гарантовано доступних функцій.
- `виконати_файл` — присутня в семантичному реєстрі, але окремої реалізації в публічному native runtime не знайдено. Не включати до переліку гарантовано доступних функцій.
- `виконати_команду` — не переносити до публічного стабільного ядра на цьому етапі: це платформно-залежна можливість запуску зовнішніх команд, яка потребує окремого дизайну безпеки, обмежень і тестування. Її наявність у старому реєстрі не є підставою для публікації.

The semantic registry contains `підключити` and `виконати_файл`, but no corresponding implementation was found in the public native runtime. They must not be advertised as supported. `виконати_команду` remains excluded from the public stable core for now: launching external commands is platform-dependent and requires a separate security, restriction, and testing design. Its presence in a legacy registry is not a reason to publish it.

## 3. Наступні перевірки / Next validation work

1. Додати окремі executable smoke-тести для базових груп, не покладаючись лише на семантичний аналіз.
2. Перевірити однакові результати для frontend `--check`, генерації C++ та виконання згенерованої програми.
3. Окремо перевірити граничні випадки Unicode, індексів, порожніх колекцій, помилкових аргументів і файлових помилок.
4. Лише після проходження тестів оновлювати публічний перелік підтримуваних built-ins.
5. Не переносити Python → Volia converter, експериментальний Win64/PE backend або непідтверджені функції.

1. Add separate executable smoke tests for the basic groups instead of relying only on semantic analysis.
2. Verify consistent results across frontend `--check`, C++ generation, and execution of the generated program.
3. Test Unicode, index boundaries, empty collections, invalid arguments, and file errors separately.
4. Update the public supported-builtins list only after the tests pass.
5. Do not transfer the Python → Volia converter, experimental Win64/PE backend, or unverified functions.

## 4. Межі аудиту / Audit limits

Цей документ фіксує статичне зіставлення реєстру та runtime. Він не заявляє про повну сумісність усіх псевдонімів, усіх платформних файлових сценаріїв або всіх граничних випадків. Наявність реалізації у runtime не замінює поведінковий тест.

This document records a static comparison of the registry and runtime. It does not claim full compatibility for every alias, platform-specific file scenario, or edge case. A runtime implementation does not replace behavioral testing.
