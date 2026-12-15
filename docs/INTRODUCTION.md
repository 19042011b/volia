# Воля (Volia)

**Воля (Volia)** — універсальна мова програмування з українським синтаксисом, що розробляється для новачків і професійних розробників.

Мета проєкту — дати змогу писати програми зрозумілим українським синтаксисом, зберігаючи можливості, необхідні для розробки програмного забезпечення.

Volia розробляється як окрема мова програмування з власним синтаксисом, лексичним і синтаксичним аналізаторами та інструментами перевірки програм.

## Поточний стан

Мова перебуває в активній розробці. Гілка `release/0.1-stable-core` містить стабільне ядро, до якого входять:

- лексичний аналізатор;
- синтаксичний аналізатор і побудова AST;
- перевірка семантики;
- синтаксис із відступами;
- проміжне представлення (IR);
- генерація коду C++;
- компоненти runtime;
- вбудовані можливості та автоматизовані тести.

Наявність компонента в гілці не означає, що мова завершена або що кожна можливість повністю перевірена. Інтеграція та перевірка окремих компонентів тривають.

## Для кого створюється Volia

Volia орієнтована на дві групи розробників:

- **Новачки** — ті, хто вивчає програмування та хоче працювати із синтаксисом, заснованим на українській мові.
- **Професійні розробники** — ті, кому потрібна мова для створення програмного забезпечення.

## Розвиток проєкту

Подальші цілі Volia описують напрям розвитку, а не гарантовані результати. Плани можуть змінюватися, відкладатися або не бути реалізованими.

---

# Volia

**Volia** is a general-purpose programming language with Ukrainian syntax, developed for beginners and professional developers.

The project's goal is to let developers write programs using understandable Ukrainian syntax while retaining capabilities needed for software development.

Volia is being developed as a distinct programming language with its own syntax, lexer, parser, and program-validation tools.

## Current status

The language is under active development. The `release/0.1-stable-core` branch contains a stable core that includes:

- a lexer;
- a parser and AST construction;
- semantic analysis;
- indentation-based syntax;
- an intermediate representation (IR);
- C++ code generation;
- runtime components;
- built-in capabilities and automated tests.

The presence of a component in the branch does not mean that the language is complete or that every capability has been fully validated. Integration and verification of individual components are ongoing.

## Who Volia is for

Volia is intended for two groups of developers:

- **Beginners** — people learning programming who want to work with syntax based on the Ukrainian language.
- **Professional developers** — people who need a language for software development.

## Project development

Volia's future goals describe its intended direction, not guaranteed outcomes. Plans may change, be postponed, or remain unimplemented.
