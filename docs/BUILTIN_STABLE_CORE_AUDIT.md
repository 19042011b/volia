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

## Зіставлення реєстру й runtime / Registry-to-runtime comparison

Статичне зіставлення 94 назв із публічного реєстру вбудованих функцій виявило відповідні гілки диспетчеризації в обох реалізаціях runtime: інтерпретаторі та native codegen. Це перевірка вихідного тексту, а не виконання кожної функції. Окреме зіставлення з приватним реєстром підтвердило, що три неперенесені функції — `підключити`, `виконати_файл` і `виконати_команду` — не входять до публічного реєстру. П'ять математичних функцій та їхні англійські псевдоніми (`син/sin`, `кос/cos`, `тан/tan`, `лог/log`, `експонента/exp`) присутні в публічному реєстрі.

A static comparison of the 94 names in the public built-in registry found corresponding dispatch branches in both runtime implementations: the interpreter and native codegen. This is a source-text check, not execution of every function. A separate comparison with the private registry confirmed that the three untransferred functions — `підключити`, `виконати_файл`, and `виконати_команду` — are absent from the public registry. Five math functions and their English aliases (`син/sin`, `кос/cos`, `тан/tan`, `лог/log`, `експонента/exp`) are present in the public registry.

## Перевірка файлових помилок / Filesystem error handling

Під час аудиту виявлено, що `створити_папку` та `список_папки` приховували окремі помилки файлової системи. Обидві реалізації runtime тепер записують помилку в `помилка_файлу()`, зокрема коли шлях для списку не є папкою. `інформація_файлу` перевіряє помилки отримання типу, розміру й часу зміни; відсутній шлях залишається звичайним негативним результатом. Читання перевіряє помилки потоку, а запис і дописування перевіряють також завершення закриття файлу. Обидва runtime узгоджені: помилка відкриття або запису завершує операцію помилкою, а не повертає різні результати залежно від backend. Видалення вважається успішним, якщо операція завершилася без помилки, зокрема коли шлях уже відсутній. `filesystem_smoke.volia` перевіряє метадані каталогу й файлу, існування каталогу, відхилення звичайного файлу як папки, очищення попередньої помилки та відсутній шлях. Ці нові зміни ще не запускалися локально або в CI.

The audit found that `створити_папку` and `список_папки` hid some filesystem errors. Both runtime implementations now record errors through `помилка_файлу()`, including when a listing path is not a directory. `інформація_файлу` checks errors while retrieving path type, size, and modification time; a missing path remains a normal negative result. Reads check stream errors, while writes and appends also check file-close completion. The two runtimes now agree: an open or write failure ends the operation with an error instead of returning backend-dependent results. Deletion is considered successful when the operation completes without an error, including when the path is already absent. `filesystem_smoke.volia` checks directory and file metadata, directory existence, rejection of a regular file as a directory, clearing of a previous error, and a missing path. These changes have not yet been run locally or in CI. Added assertions also cover insertion/removal index boundaries, reversed slice bounds, and text-splitting edge cases; their execution is not yet verified. Additional unverified assertions cover stable dictionary key/value ordering and key removal, the list-append alias, and insertion into an empty list. A separate text test group now covers missing positions, Unicode search and replacement, empty prefixes/suffixes, non-overlapping replacement, Unicode joining, and zero/empty repetition. Additional unverified tests cover Ukrainian and Latin Unicode case conversion, emoji preservation, and trimming the same four ASCII whitespace characters (space, tab, carriage return, newline) in both runtimes. Numeric conversion was statically compared across both runtimes: numbers pass through unchanged, booleans and other types are rejected, and text is fully parsed with trailing whitespace allowed; non-finite and malformed values are rejected. Unverified positive cases now cover whitespace, negative decimals, scientific notation, and the alias.

## 2. Функції, які не можна оголошувати готовими / Functions not to mark as ready

- `підключити` та `виконати_файл` мали спільний шлях завантаження модуля, але його поведінку не було покрито публічними тестами. Обидва імені вилучено з публічного runtime та семантичного реєстру до окремої перевірки контракту імпорту.
- `виконати_команду` — вилучено з публічного runtime та семантичного реєстру. Запуск довільних зовнішніх команд потребує окремого дизайну безпеки, обмежень і тестування; до стабільного ядра він не входить.

`підключити` and `виконати_файл` previously shared a module-loading path, but that behavior was not covered by public tests. Both names have been removed from the public runtime and semantic registry pending a separate import-contract review. `виконати_команду` has been removed from both the public runtime and registry. Arbitrary external command execution requires a separate security, restriction, and testing design and is not part of the stable core.

## 3. Виконані поведінкові перевірки / Completed behavioral tests

Публічний CTest-набір налаштовано на сімнадцять runtime-тестів, які компілюють і запускають згенерований C++:

- `volia_generated_cpp_runtime` — базовий runtime-сценарій;
- `volia_stable_builtins_runtime` — базові текстові й числові функції;
- `volia_stable_collections_runtime` — списки та словники;
- `volia_stable_text_numeric_extended_runtime` — розширені текстові, числові та математичні функції;
- `volia_stable_collection_mutation_runtime` — зміна списків і словників;
- `volia_stable_filesystem_runtime` — файлові й каталожні операції, включно з отриманням останньої файлової помилки.
- `volia_stable_core_helpers_runtime` — зрізи списків, універсальний пошук, перший/останній символ тексту, діапазони з додатним і від'ємним кроком, Unicode-довжину/індексацію/розділення та поведінку порожніх колекцій.
- `volia_random_integer_codegen_runtime` — генерація C++ і перевірка включних меж `випадкове_ціле`;
- `volia_rejects_invalid_number_conversion` — runtime-відхилення некоректного тексту у `число`;
- `volia_rejects_negative_square_root` — runtime-відхилення від'ємного аргументу `корінь`;
- `volia_rejects_reversed_random_bounds` — runtime-відхилення зворотних меж `випадкове_ціле`;
- `volia_rejects_nonpositive_logarithm` — runtime-відхилення нульового аргументу логарифма;
- `volia_rejects_sort_boolean_singleton` — runtime-відхилення сортування одноелементного логічного списку;
- `volia_rejects_random_lower_bound_above_int` і `volia_rejects_random_upper_bound_below_int` — відхилення меж поза повним діапазоном `int`;
- `volia_rejects_negative_logarithm` — відхилення від'ємного аргументу логарифма;
- `volia_rejects_oversized_text_split` — відхилення результату поділу, що перевищує ліміт колекції.

Разом із шістьма frontend-тестами конфігурація містить 23 тести CTest: шість frontend і сімнадцять runtime. Після останнього підтвердженого CI run `49089967964` додано дев'ять негативних runtime-тестів, виправлено узгодженість сортування одноелементних списків між runtime та додано підтримку обертання Unicode-тексту в інтерпретаторі. Ці зміни ще не запускалися локально або в CI. Додані твердження також охоплюють граничні індекси вставлення й видалення, зворотні межі зрізу та крайові випадки розділення тексту; їх виконання не підтверджено. Додано також неперевірені твердження про стабільний порядок ключів і значень словника та видалення ключа, псевдоніма додавання до списку та вставлення в порожній список. Окремий набір текстових тестів тепер охоплює відсутню позицію, Unicode-пошук і заміну, порожні префікс/суфікс, неперекривну заміну, об'єднання Unicode-тексту та нульове/порожнє повторення. Додано неперевірені тести Unicode-перетворення регістру для українських і латинських літер, збереження emoji та обрізання однакового набору з чотирьох ASCII-пробільних символів (пробіл, табуляція, повернення каретки, перенесення рядка) в обох runtime. Числове перетворення статично звірено в обох runtime: число повертається без змін, логічні значення та інші типи відхиляються, текст повністю розбирається з дозволеними завершальними пробілами; нескінченні та некоректні значення відхиляються. Додано неперевірені позитивні сценарії для пробілів, від'ємного десяткового числа, експоненційного запису й псевдоніма. GitHub Actions не запускаються через вичерпаний ліміт перевірок. Це підтверджує лише раніше перевірені сценарії, а не повноту всього API.

The public CTest suite contains seventeen runtime tests that compile and execute generated C++:

- `volia_generated_cpp_runtime` — basic runtime scenario;
- `volia_stable_builtins_runtime` — basic text and numeric functions;
- `volia_stable_collections_runtime` — lists and dictionaries;
- `volia_stable_text_numeric_extended_runtime` — extended text, numeric, and mathematical functions;
- `volia_stable_collection_mutation_runtime` — list and dictionary mutation;
- `volia_stable_filesystem_runtime` — file and directory operations, including retrieval of the last filesystem error.
- `volia_stable_core_helpers_runtime` — list slices, generic containment, first/last text character, ranges with positive and negative steps, Unicode length/indexing/splitting, and empty-collection behavior.
- `volia_random_integer_codegen_runtime` — C++ generation and inclusive-bound checks for `випадкове_ціле`;
- Nine rejection tests cover invalid number conversion, negative square root, reversed random bounds, both out-of-range integer-bound directions, zero and negative logarithm arguments, sorting a singleton boolean list, and oversized text-split results.

Together with six frontend tests, the current CTest configuration contains 23 tests. The previous CI run `49089967964` confirmed 14 tests (six frontend and eight runtime) on Ubuntu and Windows. Nine negative runtime tests are now registered; their execution has not yet been confirmed. The latest additions include two out-of-range random-integer bounds, a negative logarithm argument, and an oversized text-split result. GitHub Actions will not be triggered because the available checks quota has been exhausted. This only validates previously covered scenarios, not the completeness of the entire API. GitHub Actions will not be triggered because the available checks quota has been exhausted. This only validates previously covered scenarios, not the completeness of the entire API.


Проблему генерації для `нехай випадкове = випадкове_ціле(2, 7)` локалізовано й виправлено. Числовий оптимізатор помилково вважав будь-який числовий результат виклику придатним для native numeric lowering, хоча генератор виразів підтримує там лише літерали, ідентифікатори та арифметичні вирази. Тепер оптимізатор перевіряє форму ініціалізатора й залишає виклики у ValueRef runtime. Регресійний тест перевіряє генерацію C++ та включні межі результату. CI `49089366331` підтвердив виправлення; розширений тестовий набір `49089490872` пройшов повністю на Ubuntu та Windows.

The code-generation issue for `нехай випадкове = випадкове_ціле(2, 7)` has been isolated and fixed. The numeric optimizer incorrectly treated every numeric-returning call as eligible for native numeric lowering, although the expression generator only supports literals, identifiers, and arithmetic expressions there. The optimizer now checks the initializer's shape and leaves calls in the ValueRef runtime path. A regression test checks C++ generation and the function's inclusive result bounds. CI run `49089366331` confirmed the fix; the expanded suite `49089490872` passed on both Ubuntu and Windows.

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

## 6. Межі аудиту / Audit limits

Цей документ фіксує статичне зіставлення реєстру та runtime. Він не заявляє про повну сумісність усіх псевдонімів, усіх платформних файлових сценаріїв або всіх граничних випадків. Наявність реалізації у runtime не замінює поведінковий тест.

This document records a static comparison of the registry and runtime. It does not claim full compatibility for every alias, platform-specific file scenario, or edge case. A runtime implementation does not replace behavioral testing.

## 8. Узгодженість остачі / Modulo parity

Під час статичного зіставлення знайдено розбіжність: інтерпретатор обчислював оператор остачі через `std::fmod`, дозволяючи дробові операнди, а native runtime додатково вимагав цілі скінченні значення. Native runtime узгоджено з інтерпретатором: обидва приймають числові операнди та відхиляють нульовий дільник. До розширеного числового тесту додано дробовий і від'ємний випадки. Зміни ще не компілювалися й не виконувалися.

A static comparison found a mismatch: the interpreter used `std::fmod` and allowed fractional operands, while the native runtime additionally required finite integer values. The native runtime now matches the interpreter: both accept numeric operands and reject a zero divisor. Fractional and negative cases were added to the extended numeric test. These changes have not been compiled or executed.

## 7. Математичні функції / Mathematical functions

Статичне зіставлення виявило розбіжність: інтерпретатор відхиляв нульовий і від'ємний аргументи `лог`/`log`, тоді як прямий native-runtime dispatch викликав `std::log` без перевірки. Native runtime виправлено: обидва варіанти імені тепер вимагають додатного аргументу. Додано окремий негативний тест для від'ємного аргументу та зареєстровано його в CTest. Разом із наявним тестом нульового аргументу це охоплює обидві недопустимі області. Тестування не виконувалося.

Static comparison found a mismatch: the interpreter rejected zero and negative arguments to `лог`/`log`, while direct native-runtime dispatch called `std::log` without a guard. The native runtime is now fixed: both names require a positive argument. A separate negative-input rejection test was added and registered in CTest. Together with the existing zero-input test, both invalid domains are covered. Tests have not been executed.

Степінь, експонента, синус, косинус і тангенс наразі використовують відповідні стандартні математичні функції C++ в обох runtime. Переповнення експоненти/степеня та нечислові результати степеня не мають окремого узгодженого контракту помилок; не змінювали їхню поведінку без затвердження такого контракту й поведінкових тестів.

Power, exponential, sine, cosine, and tangent currently use the corresponding standard C++ math functions in both runtimes. Overflow in exponentiation/exponential and non-finite power results do not yet have a separately agreed error contract; their behavior was left unchanged pending an explicit contract and behavioral tests.

## 9. Узгодженість перетворення регістру / Case-conversion parity

Статичне зіставлення виявило розбіжність: інтерпретатор передавав будь-яке значення до Unicode-перетворення регістру через його текстове подання, а native runtime вимагав саме текст. Native runtime тепер спочатку використовує спільне текстове подання значення, після чого виконує Unicode-перетворення. До розширеного тесту додано числове та логічне значення. Зміни ще не компілювалися й не виконувалися.

A static comparison found a mismatch: the interpreter passed any value's text representation to Unicode case conversion, while the native runtime required a text value. The native runtime now obtains the shared text representation first and then performs Unicode case conversion. Numeric and boolean regression cases were added to the extended test. These changes have not been compiled or executed.


## 10. Точність текстового подання чисел / Numeric text-display precision

Статичне зіставлення виявило розбіжність у перетворенні числових значень на текст: інтерпретатор використовував 15 значущих цифр, а native runtime — стандартну точність потоку (зазвичай 6). Це впливало, зокрема, на `текст`, `верхній_регістр` і `нижній_регістр`, коли їхній аргумент був числом. Native runtime тепер використовує 15 значущих цифр, як інтерпретатор. Додано регресійний тест із числом підвищеної точності. Додаткові неперевірені сценарії охоплюють текстове подання списків, словників і вкладених колекцій, зокрема стабільний порядок ключів словника. Зміни ще не компілювалися й не виконувалися.

A static comparison found a mismatch when converting numeric values to text: the interpreter used 15 significant digits, while the native runtime used the stream's default precision (typically 6). This affected `текст`, `верхній_регістр`, and `нижній_регістр` when given a number. The native runtime now uses 15 significant digits, matching the interpreter. A high-precision numeric regression case was added. Additional unverified cases cover text formatting of lists, dictionaries, and nested collections, including deterministic dictionary key order. These changes have not yet been compiled or executed.


## 11. Текстове подання об'єктів / Object text display

Під час перевірки перетворення значень на текст виявлено, що інтерпретатор формував для екземплярів класів описове подання `<об'єкт НазваКласу>` (або `<порожній об'єкт>` для порожнього посилання), тоді як native runtime завершував операцію помилкою. Native runtime узгоджено з інтерпретатором для об'єктів класів. Окремий поведінковий тест для створення класу й перетворення його екземпляра на текст ще не додано. Під час перевірки native codegen виявлено важливіше обмеження: `volia_codegen_native.hpp` не має обробника оператора `Class`, тому генерація C++ для оголошення класу завершується помилкою «Unsupported ValueRef statement: Class». Отже, підтримка класів в інтерпретаторі не означає підтримку класів у native backend. Не слід оголошувати класи стабільною функцією публічного native ядра, доки не буде реалізовано й перевірено їхню генерацію. Зміни відображення об'єктів не компілювалися й не виконувалися.

A dedicated behavioral test that creates a class and converts an instance to text has not yet been added. A more important native-codegen limitation was found: `volia_codegen_native.hpp` has no handler for the `Class` statement, so C++ generation for a class declaration fails with `Unsupported ValueRef statement: Class`. Therefore, interpreter support for classes does not imply native-backend support. Classes should not be declared a stable feature of the public native core until class code generation is implemented and validated. The object-display changes have not been compiled or executed.

## 12. Контракт помилки функції `перевірити` / Assertion error contract

У разі невдалої умови інтерпретатор викликає `fail("VOLIA_ASSERTION_FAILED", ...)` і формує структуровану помилку `RuntimeFault` із кодом та позицією у вихідному коді. Native runtime також завершує невдалу перевірку винятком і додає українське та англійське повідомлення, але використовує звичайний `std::runtime_error` без коду `VOLIA_ASSERTION_FAILED` і без позиції вузла AST. Отже, обидва backend відхиляють невдалу умову, але контракт діагностики не є повністю однаковим. Це обмеження зафіксовано; зміну моделі помилок native runtime відкладено, щоб не вводити часткову або несумісну систему кодів помилок. Поведінкове порівняння не запускалося.

When an assertion condition is false, the interpreter calls `fail("VOLIA_ASSERTION_FAILED", ...)` and creates a structured `RuntimeFault` containing an error code and source position. The native runtime also rejects the failed assertion and provides Ukrainian and English messages, but throws a plain `std::runtime_error` without the `VOLIA_ASSERTION_FAILED` code or AST source position. Thus, both backends reject a failed condition, but their diagnostic contracts are not fully identical. This limitation is documented; changing the native runtime error model is deferred to avoid introducing a partial or incompatible error-code system. No behavioral comparison was executed.

## 13. Перетворення шляхів файлових функцій / Filesystem path conversion

Статичне зіставлення виявило розбіжність: інтерпретатор отримував текстове подання будь-якого значення шляху через `display()`, тоді як native runtime вимагав значення типу «текст». Native runtime тепер використовує спільне `to_text()` для шляхів файлових операцій, зокрема для обох аргументів перейменування, копіювання та переміщення. Додано сценарії з числовим значенням шляху для перевірки існування та отримання відомостей. Зміни ще не компілювалися й не виконувалися.

A static comparison found a mismatch: the interpreter converted any path value through `display()`, while the native runtime required a text value. The native runtime now uses the shared `to_text()` conversion for filesystem paths, including both arguments to rename, copy, and move operations. Regression scenarios using a numeric path value were added for existence checks and metadata lookup. These changes have not yet been compiled or executed.

## 14. Узгодженість діагностик native runtime / Native-runtime diagnostic parity

Статичне зіставлення виявило ширшу відмінність у контракті помилок. Інтерпретатор використовує структуровані `RuntimeFault` із кодами на кшталт `VOLIA_INDEX_OUT_OF_RANGE`, `VOLIA_RANGE_LIMIT`, `VOLIA_VALUE_ERROR` та `VOLIA_COLLECTION_LIMIT`. Публічний native runtime наразі централізує помилки через `type_error()`, який кидає звичайний `std::runtime_error` із двомовним текстом, але без еквівалентного коду помилки та позиції AST.

Приклади, підтверджені статичним зіставленням:
- видалення останнього елемента порожнього списку: інтерпретатор використовує `VOLIA_INDEX_OUT_OF_RANGE`, native runtime — загальну помилку;
- некінцеві межі або крок `діапазон`: інтерпретатор розрізняє `VOLIA_RANGE_LIMIT` і `VOLIA_VALUE_ERROR`, native runtime повідомляє текстом без структурованого коду;
- перевищення ліміту списку під час додавання/вставлення: інтерпретатор використовує `VOLIA_COLLECTION_LIMIT`, native runtime повідомляє загальною помилкою.

Це не доводить розбіжності успішних результатів цих операцій, але означає, що діагностика та програмна обробка помилок між backend не є повністю сумісними. Повне виправлення потребує узгодженого типу native runtime-помилки з кодом і, за можливості, позицією джерела; просте перейменування повідомлень не відновить цей контракт. Зміну моделі помилок відкладено, щоб не створювати часткову систему. Компіляція та поведінкове тестування не виконувалися.

A broader difference in the error contract was found by static comparison. The interpreter uses structured `RuntimeFault` values with codes such as `VOLIA_INDEX_OUT_OF_RANGE`, `VOLIA_RANGE_LIMIT`, `VOLIA_VALUE_ERROR`, and `VOLIA_COLLECTION_LIMIT`. The public native runtime currently routes errors through `type_error()`, which throws a plain `std::runtime_error` with bilingual text but no equivalent error code or AST source position.

Examples confirmed by static comparison:
- removing the last item from an empty list: the interpreter uses `VOLIA_INDEX_OUT_OF_RANGE`, while the native runtime raises a generic error;
- invalid finite bounds or step for `range`: the interpreter distinguishes `VOLIA_RANGE_LIMIT` and `VOLIA_VALUE_ERROR`, while the native runtime provides text without a structured code;
- exceeding a list-size limit during append/insert: the interpreter uses `VOLIA_COLLECTION_LIMIT`, while the native runtime raises a generic error.

This does not establish a difference in successful operation results, but it means diagnostics and programmatic error handling are not fully compatible between backends. A complete fix requires a consistent native runtime error type carrying an error code and, where possible, source position; merely changing message text would not restore that contract. The error model change is deferred to avoid introducing a partial system. Compilation and behavioral tests have not been performed.


## 15. Межі випадкового цілого / Random-integer bounds

Статичне зіставлення виявило спільну помилку перевірки діапазону в обох runtime: нижня межа перевірялася лише на вихід за мінімум int, а верхня — лише на вихід за максимум int. Через це нижня межа могла перевищувати максимум, а верхня — бути меншою за мінімум. Обидва runtime тепер перевіряють кожну межу на повний діапазон int. Додано два негативні сценарії для цих протилежних випадків і зареєстровано їх у CTest. Компіляція та виконання тестів не проводилися.

Static comparison found a shared range-validation bug in both runtimes: the lower bound was checked only against the minimum of int, while the upper bound was checked only against the maximum. As a result, the lower bound could exceed the maximum, and the upper bound could be below the minimum. Both runtimes now validate each bound against the full int range. Two negative scenarios cover these opposite cases and are registered in CTest. Compilation and test execution have not been performed.

## 16. Ліміт результату поділу тексту / Text-split result limit

Статичне зіставлення виявило, що native runtime перевіряв кількість елементів результату `розділити` через `make_list()`, а інтерпретатор додавав частини без перевірки ліміту колекції. Інтерпретатор тепер перевіряє ліміт перед кожним додаванням частини та повертає `VOLIA_COLLECTION_LIMIT`, якщо результат перевищив 100 000 елементів. Додано негативний сценарій, який розділяє текст на 100 001 символ. Тест зареєстровано в CTest; компіляцію та виконання не проводили.

A static comparison found that the native runtime checked the number of items produced by `split` through `make_list()`, while the interpreter appended parts without checking the collection limit. The interpreter now checks the limit before appending each part and raises `VOLIA_COLLECTION_LIMIT` when the result would exceed 100,000 items. A negative scenario splits text into 100,001 characters. The test is registered in CTest; compilation and execution have not been performed.
