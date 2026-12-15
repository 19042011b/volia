# Можливості Volia / Volia Features

> **Статус / Status:** документ описує публічне стабільне ядро в гілці `release/0.1-stable-core`. Наявність функції в коді або реєстрі не завжди означає, що її поведінку повністю перевірено.

## 1. Можливості frontend / Frontend capabilities

Публічний frontend Volia реалізує такі етапи обробки програм:

- **Лексичний аналіз** — перетворення початкового тексту на послідовність лексем.
- **Синтаксичний аналіз** — розбір структури програми та побудова AST.
- **Семантичний аналіз** — перевірка семантичної коректності програми.
- **Синтаксис із відступами** — підтримка альтернативного запису структури програми через відступи.
- **Проміжне представлення (IR)** — формування проміжного подання програми.
- **Генерація C++** — перетворення програми Volia на код C++.

Frontend має окремі режими командного рядка для токенізації, AST, перевірки, IR та генерації C++.

## 2. Виконання програм / Program execution

У публічному ядрі наявні:

- runtime для виконання операцій над значеннями;
- інтерпретатор;
- адаптер runtime для згенерованого C++;
- окремий CLI-застосунок `volia_run`.

Інтеграційні тести перевіряють компіляцію та виконання згенерованого C++ із публічними runtime-компонентами.

Це не означає, що всі можливості runtime або всі сценарії виконання повністю перевірені.

## 3. Вбудовані можливості / Built-in capabilities

Статичний аудит виявив 94 назви у публічному реєстрі вбудованих функцій. Нижче наведено основні групи, знайдені в runtime.

### Значення та виведення

- порожнє значення;
- виведення результатів;
- визначення типу;
- логічні перетворення;
- перевірки тверджень.

### Числа та математика

- абсолютне значення;
- степінь і квадратний корінь;
- округлення, підлога та стеля;
- мінімум, максимум і обмеження значень;
- випадкове ціле число;
- тригонометричні функції;
- логарифм та експонента.

### Перетворення та довжина

- перетворення значень на текст;
- перетворення тексту на число;
- отримання довжини або розміру.

### Списки

- створення діапазонів;
- отримання першого й останнього елементів;
- отримання елемента або зрізу;
- додавання, вставлення та видалення елементів;
- очищення й обертання списку;
- сортування;
- сума та середнє значення.

### Словники

- перевірка наявності ключа;
- отримання значення за ключем;
- отримання ключів і значень;
- видалення ключа.

### Текст

- обрізання пробілів;
- повторення тексту;
- розділення та об'єднання;
- перевірка префікса й суфікса;
- пошук і заміна;
- перетворення регістру.

### Файли та каталоги

- читання, запис і дописування файлів;
- перевірка існування;
- створення папок;
- видалення, перейменування, копіювання та переміщення;
- отримання списку папки й інформації про файл;
- отримання останньої файлової помилки.

**Важливо:** наявність цих груп підтверджена статичним аудитом runtime. Це не є доказом повної поведінкової сумісності кожної функції.

## 4. Перевірки та тестування / Validation and testing

Поточна конфігурація CMake містить 25 тестів CTest:

- 6 тестів frontend;
- 17 runtime-тестів;
- 2 тести окремого CLI-інтерпретатора.

Тестові сценарії охоплюють:

- токенізацію, AST, семантичну перевірку та IR;
- генерацію C++;
- виконання згенерованого коду;
- базові вбудовані функції;
- списки й словники;
- текстові, числові та математичні операції;
- файлові операції;
- Unicode у вибраних операціях;
- обробку деяких некоректних аргументів;
- запуск програм через CLI.

Раніше підтверджені запуски GitHub Actions успішно перевіряли окремі набори тестів на Ubuntu та Windows. Однак після останніх змін до тестового набору частина нових перевірок ще не була виконана.

Тому кількість тестів у конфігурації не слід трактувати як кількість успішно пройдених тестів.

## 5. Відомі обмеження / Known limitations

- Не всі вбудовані функції мають повне поведінкове тестове покриття.
- Частина нових runtime-тестів ще не запускалася.
- Інтеграція окремих компонентів і перевірка граничних випадків тривають.
- Необов'язкові GUI та AI-інтеграції не входять до типової публічної збірки.
- Публічне стабільне ядро не слід вважати завершеним автономним інструментарієм для всіх заявлених сфер розробки.
- Python → Volia converter не входить до публічного стабільного ядра.

---

# Volia Features

> **Status:** This document describes the public stable core in the `release/0.1-stable-core` branch. The presence of a function in the source code or registry does not always mean that its behavior has been fully tested.

## 1. Frontend capabilities

The public Volia frontend implements the following program-processing stages:

- **Lexical analysis** — converts source text into a sequence of tokens.
- **Parsing** — analyzes program structure and builds an AST.
- **Semantic analysis** — checks the semantic correctness of a program.
- **Indentation-based syntax** — supports an alternative way to express program structure through indentation.
- **Intermediate representation (IR)** — produces an intermediate program representation.
- **C++ code generation** — translates Volia programs into C++ code.

The frontend provides separate command-line modes for tokenization, AST output, validation, IR output, and C++ generation.

## 2. Program execution

The public core includes:

- a runtime for operations on values;
- an interpreter;
- a runtime adapter for generated C++;
- a standalone CLI application named `volia_run`.

Integration tests check the compilation and execution of generated C++ using the public runtime components.

This does not mean that every runtime capability or execution scenario has been fully validated.

## 3. Built-in capabilities

A static audit identified 94 names in the public built-in registry. The following major groups were found in the runtime.

### Values and output

- empty values;
- output;
- type inspection;
- boolean conversions;
- assertions.

### Numbers and mathematics

- absolute value;
- powers and square roots;
- rounding, floor, and ceiling;
- minimum, maximum, and value clamping;
- random integers;
- trigonometric functions;
- logarithm and exponential.

### Conversion and length

- converting values to text;
- converting text to numbers;
- retrieving length or size.

### Lists

- creating ranges;
- retrieving the first and last elements;
- retrieving elements and slices;
- appending, inserting, and removing elements;
- clearing and reversing lists;
- sorting;
- sum and average.

### Dictionaries

- checking whether a key exists;
- retrieving a value by key;
- retrieving keys and values;
- removing a key.

### Text

- trimming whitespace;
- repeating text;
- splitting and joining;
- checking prefixes and suffixes;
- searching and replacing;
- changing letter case.

### Files and directories

- reading, writing, and appending files;
- checking whether paths exist;
- creating directories;
- deleting, renaming, copying, and moving;
- listing directory contents and retrieving file information;
- retrieving the latest filesystem error.

**Important:** the presence of these groups is supported by a static runtime audit. It does not prove full behavioral compatibility for every function.

## 4. Validation and testing

The current CMake configuration contains 25 CTest tests:

- 6 frontend tests;
- 17 runtime tests;
- 2 standalone interpreter CLI tests.

Test scenarios cover:

- tokenization, AST, semantic validation, and IR;
- C++ code generation;
- execution of generated code;
- basic built-in functions;
- lists and dictionaries;
- text, numeric, and mathematical operations;
- filesystem operations;
- Unicode in selected operations;
- handling of some invalid arguments;
- running programs through the CLI.

Previously confirmed GitHub Actions runs successfully tested specific test suites on Ubuntu and Windows. However, some tests added after the latest confirmed runs have not yet been executed.

Therefore, the number of tests in the configuration must not be interpreted as the number of tests that have passed.

## 5. Known limitations

- Not all built-in functions have complete behavioral test coverage.
- Some recently added runtime tests have not yet been executed.
- Integration of individual components and edge-case validation are ongoing.
- Optional GUI and AI integrations are not part of the default public build.
- The public stable core should not be considered a completed standalone toolchain for every intended software-development domain.
- The Python-to-Volia converter is not part of the public stable core.
