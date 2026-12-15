# Проверка проекта, 15 декабря 2026 года

**Свежая сборка: GCC 16.2.0, CMake 4.5.1, Windows x64, C++17.**

- CMake: конфигурация и компиляция завершены успешно.
- CTest: 1/1 тестовая цель пройдена; внутри неё 24/24 модульных случая.
- Расширенная HTTP-проверка: 63/63.
- Встроенные проверки сервера: 21/21.
- LAN-режим: /health и /palindrome.html доступны через IPv4 этого ПК.
- Реальный запрос с телефона и сборка MSVC ещё не проверены.

Ожидаемые 400, 401, 403, 404 и 409 проверяют корректные отказы; это успешные случаи проверки.

| № | Сценарий | HTTP | Итог |
|---:|---|---:|---|
| 1 | Health | 200 | PASS |
| 2 | Custom browser client | 200 | PASS |
| 3 | General browser client | 200 | PASS |
| 4 | CORS preflight | 204 | PASS |
| 5 | Unknown route | 404 | PASS |
| 6 | Calculation requires login | 401 | PASS |
| 7 | Anonymous profile | 401 | PASS |
| 8 | Anonymous admin tests | 401 | PASS |
| 9 | Invalid login | 401 | PASS |
| 10 | Invalid registration | 400 | PASS |
| 11 | Registration | 200 | PASS |
| 12 | Duplicate registration | 409 | PASS |
| 13 | New user login | 200 | PASS |
| 14 | New user profile | 200 | PASS |
| 15 | Session refresh | 200 | PASS |
| 16 | Profile after refresh | 200 | PASS |
| 17 | Russian palindrome | 200 | PASS |
| 18 | English counterexample | 200 | PASS |
| 19 | Saved calculation history | 200 | PASS |
| 20 | Standard user login | 200 | PASS |
| 21 | History isolation | 200 | PASS |
| 22 | Automatic mixed alphabet | 200 | PASS |
| 23 | Yo and lower case | 200 | PASS |
| 24 | Punctuation cleanup | 200 | PASS |
| 25 | Digits retained | 200 | PASS |
| 26 | 999 source characters | 200 | PASS |
| 27 | 1000 Russian characters | 200 | PASS |
| 28 | Over limit 1001 | 400 | PASS |
| 29 | Empty text | 400 | PASS |
| 30 | Only separators | 400 | PASS |
| 31 | Wrong alphabet | 400 | PASS |
| 32 | Unknown language | 400 | PASS |
| 33 | Missing language | 400 | PASS |
| 34 | Wrong JSON type | 400 | PASS |
| 35 | Unknown JSON field | 400 | PASS |
| 36 | Malformed JSON | 400 | PASS |
| 37 | Duplicate JSON key | 400 | PASS |
| 38 | Invalid UTF-8 | 400 | PASS |
| 39 | Escaped Unicode | 200 | PASS |
| 40 | Example statistics module | 200 | PASS |
| 41 | Statistics invalid input | 400 | PASS |
| 42 | Authenticated common history | 200 | PASS |
| 43 | Public counters | 200 | PASS |
| 44 | Public history | 200 | PASS |
| 45 | User cannot list accounts | 403 | PASS |
| 46 | User cannot run admin tests | 403 | PASS |
| 47 | User cannot read logs | 403 | PASS |
| 48 | Administrator login | 200 | PASS |
| 49 | Admin account list | 200 | PASS |
| 50 | Admin logs | 200 | PASS |
| 51 | All built-in admin tests | 200 | PASS |
| 52 | User cannot change another password | 403 | PASS |
| 53 | Reject short password | 400 | PASS |
| 54 | Change own password | 200 | PASS |
| 55 | Old password rejected | 401 | PASS |
| 56 | New password accepted | 200 | PASS |
| 57 | Logout current session | 200 | PASS |
| 58 | Logged-out token rejected | 401 | PASS |
| 59 | User cannot delete account | 403 | PASS |
| 60 | Owner deletion protected | 400 | PASS |
| 61 | Missing user deletion | 404 | PASS |
| 62 | Admin deletes temporary user | 200 | PASS |
| 63 | Deleted account cannot login | 401 | PASS |

## Подтверждённые ограничения учебного каркаса

1. Исходная функция write_log не заполняет datetime.
2. В исходной схеме нет внешнего ключа с каскадом: работы удалённой тестовой записи остались в works.
3. В базовом модуле авторизации используется упрощённый jget, а смена пароля сама по себе не отзывает все сессии. Эти доработки разобраны в тренировочных заданиях.

Это отчёт о конкретном прогоне, а не утверждение о проверке всех возможных входных данных.
