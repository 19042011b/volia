# Перенесення стабільного ядра / Stable Core Transfer

## Українська

Ця гілка призначена для підготовки стабільних можливостей приватної розробки до публікації у «Волі 0.1». Вона не змінює `main`, доки перенесені компоненти не пройдуть перевірки.

### Правила перенесення

- До публічної версії потрапляють лише реалізовані та перевірені можливості.
- Конвертер Python → Volia та всі його файли, режими CLI й залежності не публікуються.
- Кожен компонент проходить перевірку залежностей, збірки та регресійних тестів.
- Коментарі, діагностика, документація та приклади мають містити українську й англійську версії.
- Експериментальні компоненти та непідтверджені API залишаються у приватному репозиторії.

### Попередній аудит

Нативний C++ frontend містить лексер, парсер, AST, аналіз типів, обробку відступів, IR і генератор C++. Водночас точка входу `volia_frontend.cpp` безпосередньо підключає `volia_python_converter.hpp` і містить режим `--from-python`. Тому копіювати її без розділення не можна.

Окремі файли ядра містять коментарі або діагностичні повідомлення лише однією мовою чи застарілі російськомовні фрагменти. Перед публікацією їх потрібно привести до двомовного формату. Наявність файлу в приватному репозиторії сама по собі не означає, що функція стабільна.

### Черговість робіт

1. Відокремити конвертер Python → Volia від публічного frontend.
2. Підготувати двомовну точку входу та повідомлення про помилки.
3. Перенести лексер, парсер, AST і режим відступів разом із тестами.
4. Перенести семантичний аналіз і лише ті можливості IR/C++-генератора, які підтверджені тестами.
5. Перенести стабільні runtime-компоненти окремо від експериментальних API.
6. Запустити публічну збірку й регресійні тести; після успіху підготувати PR до `main`.

## English

This branch prepares stable features from private development for publication in Volia 0.1. It does not modify `main` until transferred components pass validation.

### Transfer rules

- Only implemented and verified features may enter the public release.
- The Python → Volia converter, including its files, CLI modes, and dependencies, must remain private.
- Every component must pass dependency, build, and regression checks.
- Comments, diagnostics, documentation, and examples must be available in both Ukrainian and English.
- Experimental components and unverified APIs remain in the private repository.

### Initial audit

The native C++ frontend contains a lexer, parser, AST, semantic analysis, indentation handling, IR, and a C++ source generator. However, `volia_frontend.cpp` directly includes `volia_python_converter.hpp` and implements the `--from-python` mode. It must not be copied before that dependency is separated.

Some core files contain comments or diagnostics in only one language, as well as outdated Russian-language fragments. They must be converted to the required bilingual format before publication. A file's presence in the private repository does not, by itself, prove that its functionality is stable.

### Work sequence

1. Separate the Python → Volia converter from the public frontend.
2. Prepare a bilingual entry point and diagnostic messages.
3. Transfer the lexer, parser, AST, and indentation mode with their tests.
4. Transfer semantic analysis and only those IR/C++ generator features covered by tests.
5. Transfer stable runtime components separately from experimental APIs.
6. Run public builds and regression tests; after they pass, prepare a PR to `main`.


## Поточний стан / Current status

### Перенесено / Transferred

- `src/volia_unicode.hpp` — таблиці Unicode 15.1.0 для ідентифікаторів.
- `src/volia_ast_json.hpp` — базові структури токенів, позицій, помилок і AST JSON.
- `src/volia_lexer.hpp` — лексичний аналізатор; коментарі та повідомлення помилок оформлено українською й англійською.
- `src/volia_indent.hpp` — перетворення відступів на потік токенів; повідомлення помилок оформлено українською й англійською.

### Перевірки / Validation

Файли повторно отримано з публічної гілки після комітів і перевірено їхні SHA. Інтегровану збірку та тести ще не виконано. Наявний тест `test_cpp_frontend_indent_stage3.sh` запускає приватний конвертер дужок у відступи через Python, тому його не можна переносити до публічного репозиторію без відокремлення цієї залежності.

The files were fetched again from the public branch after committing and their SHAs were checked. An integrated build and tests have not yet been run. The existing `test_cpp_frontend_indent_stage3.sh` invokes the private brace-to-indentation converter through Python, so it must not be copied into the public repository until that dependency is separated.


- `src/volia_parser.hpp` — синтаксичний аналізатор AST. Додано явні стандартні заголовки та україномовно-англомовні повідомлення діагностики.

- `src/volia_parser.hpp` — native AST parser. Explicit standard-library includes were added, and parser diagnostics are bilingual.

Парсер перенесено окремо від frontend; жодних файлів Python-конвертера разом із ним не додано. Перевірку інтеграції парсера з frontend ще не виконано.


## Semantic analyzer / Семантичний аналізатор

- Public file / Публічний файл: `src/volia_semantics.hpp`
- Private source / Приватне джерело: `volia_semantics.hpp`
- Source revision / Ревізія джерела: `f4cb462b77b67ad46913deb9a9f7933a039de835`
- Public commit / Публічний коміт: `8a68a690566d388b2ad3bcdd88931a8dc2eaa004`
- Diagnostic codes have Ukrainian and English messages; source comments are bilingual. / Діагностика має українські й англійські повідомлення; коментарі двомовні.
- Integration build and semantic tests have not yet been run. / Інтеграційну збірку та тести семантики ще не виконано.


## Native IR generator / Генератор нативного IR

- Public file / Публічний файл: `src/volia_ir_native.hpp`
- Private source / Приватне джерело: `volia_ir_native.hpp`
- Source revision / Ревізія джерела: `dd3f8644893b241a1dff28ab650989d79ec60ad9`
- Public commit / Публічний коміт: `8e5e456cf3f73e0a4be508e8641b6feb94b36abe`
- Error messages and comments are bilingual. / Повідомлення про помилки й коментарі двомовні.
- Depends on the AST and semantic analyzer headers. / Залежить від заголовків AST і семантичного аналізатора.
- Integration build and IR tests have not yet been run. / Інтеграційну збірку та тести IR ще не виконано.


## Native C++ code generator / Генератор нативного коду C++

- Public file / Публічний файл: `src/volia_codegen_native.hpp`
- Private source / Приватне джерело: `volia_codegen_native.hpp`
- Source revision / Ревізія джерела: `27de6a45d308f6e539751d3942a889f1888dce6e`
- Public commit / Публічний коміт: `276372f17b6b58d50101fa1fc9952cba2f786529`
- Error messages and source comments are bilingual. / Повідомлення про помилки й коментарі двомовні.
- The generator does not include or invoke the private Python converter. / Генератор не містить і не викликає приватний конвертер Python.
- Integration build and generated-code tests have not yet been run. / Інтеграційну збірку та тести згенерованого коду ще не виконано.

## Runtime core / Основа середовища виконання

- Public file / Публічний файл: `src/volia_runtime_core.hpp`
- Private source / Приватне джерело: `volia_runtime_core.hpp`
- Source revision / Ревізія джерела: `10134bbb1291c31bcd7f889847fafcabc4a14188`
- Public commit / Публічний коміт: `4dda490c3cf3c8cb767658afba16c75141e3fdcb`
- Runtime limit and allocation diagnostics now include English translations. / Повідомлення про ліміти runtime та виділення пам'яті доповнені англійським перекладом.
- Integration build and runtime tests have not yet been run. / Інтеграційну збірку й тести runtime ще не виконано.

## Public frontend foundation / Основа публічного frontend

- Public file / Публічний файл: `src/volia_frontend.cpp`
- Source revision / Ревізія джерела: `3e336931c6aef1e98fc13b405ab65bfe91e9e45e`
- Public commit / Публічний коміт: `925a442b0613d34a9b676a510683809aa14bc5c6`
- The public frontend was separated from the private Python converter. Its converter include, CLI switch, translation path, and output-file handling were removed. / Публічний frontend відокремлено від приватного конвертера Python. Видалено підключення конвертера, параметр CLI, шлях трансляції та обробку вихідного файлу конвертера.
- A post-commit fetch confirmed that the public source contains no Python/converter references. / Повторне отримання після коміту підтвердило відсутність згадок Python/конвертера у публічному файлі.

## Build configuration / Конфігурація збирання

- Added a minimal CMake project that builds only the public native frontend with C++17. / Додано мінімальний проєкт CMake, який збирає лише публічний нативний frontend із C++17.
- Added GitHub Actions build jobs for Ubuntu and Windows. / Додано завдання GitHub Actions для збирання на Ubuntu та Windows.
- The workflow has been committed, but no run result is available yet. / Workflow додано до репозиторію, але результату його запуску поки немає.

## Remaining runtime audit / Подальший аудит runtime

- `src/volia_runtime.hpp` and `src/volia_codegen_runtime.hpp` have been transferred and are used by generated-C++ runtime tests. / `src/volia_runtime.hpp` і `src/volia_codegen_runtime.hpp` перенесено та використовуються runtime-тестами згенерованого C++.
- The runtime audit identified optional GUI/AI compile-time dependencies and a Windows-specific process API path. These must be isolated or explicitly documented before publication. / Під час аудиту виявлено необов'язкові залежності GUI/AI та Windows-специфічний шлях роботи з процесами. Перед публікацією їх потрібно ізолювати або чітко задокументувати.
- Runtime diagnostics have English companion messages for mapped runtime error codes; a full repository-wide audit of all diagnostics and inline comments is still pending. / Для зіставлених кодів помилок runtime додано англійські відповідники; повний аудит усіх діагностичних повідомлень та inline-коментарів репозиторію ще триває.

## Frontend build validation / Перевірка збирання frontend

- Public CMake configuration builds `src/volia_frontend.cpp` with C++17. / Публічна конфігурація CMake збирає `src/volia_frontend.cpp` із C++17.
- Six CTest smoke tests cover `--tokens`, `--ast`, `--check`, `--ir`, `--cpp`, and indentation-mode `--check`. / Шість тестів CTest перевіряють режими `--tokens`, `--ast`, `--check`, `--ir`, `--cpp` та `--check` із синтаксисом відступів.
- GitHub Actions run `49027516463` completed successfully on both Ubuntu and Windows. Both CMake builds and all six CTest tests passed. / Запуск GitHub Actions `49027516463` успішно завершився на Ubuntu та Windows. Обидві збірки CMake і всі шість тестів CTest пройшли.
- This validates the public frontend foundation only. It does not validate generated programs against the runtime adapter, because the runtime headers have not yet been transferred. / Це підтверджує лише основу публічного frontend. Перевірка згенерованих програм із runtime-адаптером ще не виконана, оскільки заголовки runtime поки не перенесено.

## Runtime headers transferred / Перенесені заголовки runtime

- `src/volia_runtime_core.hpp` — public memory/context allocator core. Source: `volia_runtime_core.hpp` at `10134bbb1291c31bcd7f889847fafcabc4a14188` (private source revision recorded in transfer history). Public content SHA: `9e864ac1e0ae8383ab7f1c58dc3b2255e640f7d4`.
- `src/volia_runtime.hpp` — runtime value model, evaluator, built-ins, imports, and platform process support. Private source blob: `dd49ce905ae3133db0e3a5ae1492a485fa55289d`. Public content SHA: `b9fc041c52e718e30c6d94018338a4a0c585b5cd`.
- `src/volia_codegen_runtime.hpp` — public adapter used by generated C++ output. Private source blob: `db952222c3b02c38d9d92318b210d2cd402166cf`. Public content SHA: `f2107ad06a1ffc583f0736490b17cea23d6ea862`.
- Runtime error codes now have English companion messages alongside Ukrainian diagnostics. The native codegen adapter also maps its common type/runtime errors to English. / Коди помилок runtime тепер мають англійські відповідники поряд з українськими повідомленнями. Адаптер native codegen також перекладає основні помилки типів і runtime.
- Optional GUI and AI integrations remain behind compile-time flags and are not enabled by the public default build. Their external implementation folders have not been transferred. / Необов'язкові інтеграції GUI та AI залишаються за прапорцями компіляції й не вмикаються типовою публічною збіркою. Їхні зовнішні каталоги реалізацій не перенесено.
- Added a generated-C++ integration target: CMake asks the public frontend to generate C++ from `tests/smoke.volia`, then compiles that generated source against the public runtime headers and runs it through CTest. / Додано інтеграційний тест згенерованого C++: CMake запускає публічний frontend для генерації C++ з `tests/smoke.volia`, компілює результат із публічними заголовками runtime та запускає його через CTest.
- GitHub Actions run `49083830994` completed successfully on Ubuntu and Windows. Both builds and all seven CTest tests passed on each platform, including generated C++ compilation and execution. / Запуск GitHub Actions `49083830994` успішно завершився на Ubuntu та Windows. Обидві збірки та всі сім тестів CTest пройшли на кожній платформі, включно з компіляцією та виконанням згенерованого C++.
- The Windows integration build initially exposed `windows.h` min/max macro collisions. Defining `NOMINMAX` before including Windows headers fixed the issue; the subsequent cross-platform run passed. / Початкова інтеграційна збірка Windows виявила конфлікт макросів `min`/`max` із `windows.h`. Визначення `NOMINMAX` перед підключенням заголовків Windows усунуло проблему; наступний запуск на обох платформах пройшов успішно.



## License and public language policy / Ліцензія та мовна політика

- The public branch already contains `LICENSE` version 1.0 with Ukrainian and English sections and all 16 sections of the approved project license. / У публічній гілці вже є `LICENSE` версії 1.0 з українською та англійською частинами й усіма 16 розділами затвердженої ліцензії проєкту.
- The license requires Volia and developer attribution in distributed projects, permits commercial and closed-source applications, does not require advertising or revenue payments, and requires written permission to distribute modified versions of the Volia language itself. / Ліцензія вимагає зазначати Volia та розробників у поширюваних проєктах, дозволяє комерційні й закриті застосунки, не вимагає реклами чи відрахувань і передбачає письмовий дозвіл на поширення змінених версій самої мови Volia.
- Public documentation is maintained in Ukrainian and English. Russian-language public documentation is not part of this branch. / Публічна документація ведеться українською та англійською. Російськомовна публічна документація до цієї гілки не входить.



## Актуальний стан перевірки / Current validation status — 2026-12-13

### Runtime та CI

- До публічної гілки перенесено `src/volia_runtime.hpp` і `src/volia_codegen_runtime.hpp`; вони використовуються під час компіляції згенерованих C++ smoke-тестів.
- Поточна конфігурація CTest містить 19 тестів: шість frontend і тринадцять runtime. Після останнього підтвердженого CI-запуску додано п'ять негативних runtime-тестів; файлові перевірки розширено, виправлено розбіжність сортування одноелементних списків між runtime та додано обертання Unicode-тексту в інтерпретаторі. Усі ці останні зміни ще не запускалися локально або в CI.
- Статичне зіставлення знайшло всі 94 назви публічного реєстру в диспетчеризації обох runtime-реалізацій. Це перевірка вихідного тексту, а не підтвердження поведінки під час виконання.
- Останній підтверджений CI run `49089967964` успішно виконав 14 тестів на Ubuntu та Windows (шість frontend і вісім runtime). Після нього додано чотири негативні runtime-тести; вони ще не запускалися. GitHub Actions не запускаються через вичерпаний ліміт перевірок.
- Runtime-перевірки охоплюють базові функції, списки й словники, розширені текстові/числові функції, зміну колекцій, файлові операції, зрізи, універсальний пошук, діапазони з від'ємним кроком, Unicode-довжину/індексацію/розділення, порожні колекції та генерацію виклику `випадкове_ціле` зі змінною й перевіркою меж. Це не є повною перевіркою всього стандартного API.
- Збій `випадкове_ціле` виправлено: числовий оптимізатор більше не намагається обробляти виклики функцій як прості native numeric expressions. Регресійний тест перевіряє генерацію й включні межі; run `49089490872` успішний на Ubuntu та Windows.


- Під час статичного аудиту виявлено недосяжність runtime-гілок `син`, `кос`, `тан`, `лог` та `експонента` через некоректну умову зовнішнього `if`. Умову виправлено; до runtime-тесту додано виклики зі змінним аргументом. Також `лог` тепер відхиляє нульовий і від'ємний аргумент. Ці зміни ще не виконувалися локально або в CI. / Static review found that runtime branches for `sin`, `cos`, `tan`, `log`, and `exp` were unreachable because of an incorrect outer `if` condition. The condition was fixed and variable-argument calls were added to the runtime test. `log` now also rejects zero and negative arguments. These changes have not yet been run locally or in CI.

### Виключені функції

- `підключити`, `виконати_файл` і `виконати_команду` не входять до публічного реєстру стабільних вбудованих функцій.
- Негативні тести через `--check` були прибрані, оскільки цей режим не перевіряє доступність довільних імен функцій під час runtime. Не слід трактувати результат `--check` як доказ того, що кожен невідомий виклик буде відхилено.
- Python → Volia converter та його залежності залишаються приватними. Гілка `main` не змінювалася.

### Мовний аудит

Повторну перевірку окремих рядків коментарів виконано у п'яти основних файлах: `volia_runtime.hpp`, `volia_runtime_core.hpp`, `volia_codegen_runtime.hpp`, `volia_frontend.cpp` і `volia_semantics.hpp`. У перевірених standalone-коментарях не залишилося рядків лише однією мовою. Це не є повним аудитом усіх inline-коментарів і всіх файлів репозиторію.

### Remaining work

- Розширити поведінкове покриття граничних випадків та решти стабільних вбудованих функцій.
- Завершити повний аудит публічної документації, коментарів і діагностичних повідомлень.
- Перевірити повний склад релізу й залежності перед окремим погодженням перенесення до `main`.

