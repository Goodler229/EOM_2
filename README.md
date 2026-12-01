# Лабораторна робота 2. Від C до Assembly та machine code

Мета: простежити шлях `C → компілятор → Assembly → асемблер → machine code → CPU`
і навчитися читати простий x86-64 Assembly, співвідносячи його з конструкціями C.

## Середовище та відтворення

Усі результати нижче — це реальний вивід компілятора для архітектури **x86-64**
у синтаксисі Intel. Конкретні адреси, байти та порядок інструкцій залежать від
версії компілятора, тому у вашому середовищі вони можуть дещо відрізнятися.

> Примітка. Наведені тут лістинги отримано на macOS, де `gcc` — це Apple clang 21,
> з ключем `-arch x86_64`, а дизасемблер — `objdump` з LLVM. Тому функції мають
> префікс `_` (`_main`, `_calculate`), а файл має формат Mach-O, не ELF. У GitHub
> Codespaces (Ubuntu, GNU GCC, GNU objdump) ключ `-arch` не потрібен, і команди
> збігаються з методичкою. Код буде трохи інший: наприклад, GCC при `-O0` зазвичай
> пише `mov edx, ...; mov eax, ...; add eax, edx` замість `add eax, dword ptr [rbp - 8]`,
> а GCC `-O2` вбудовує `calculate` прямо в `main`. Логіка та сама.

Команди (Codespaces / Ubuntu):

```bash
gcc -Wall -Wextra -O0 arithmetic.c -o arithmetic
gcc -Wall -Wextra -O0 -S -masm=intel arithmetic.c -o arithmetic_intel.s
gcc -Wall -Wextra -O0 -S -masm=intel operations.c -o operations.s
gcc -Wall -Wextra -O0 -S -masm=intel condition.c -o condition.s
gcc -Wall -Wextra -O0 -S -masm=intel loop.c -o loop.s
gcc -Wall -Wextra -O0 operations.c -o operations && objdump -d -M intel operations
gcc -O0 -S -masm=intel operations.c -o operations_O0.s
gcc -O2 -S -masm=intel operations.c -o operations_O2.s
gcc -O0 -S -masm=intel optimize.c -o optimize_O0.s
gcc -O2 -S -masm=intel optimize.c -o optimize_O2.s
gcc -Wall -Wextra -O0 analyze.c -o analyze && objdump -d -M intel analyze
```

Згенеровані `.s` та виконувані файли не комітяться (див. `.gitignore`): їх можна
відтворити командами вище.

Результати запуску:

| Програма | Вивід |
|---|---|
| `arithmetic` | `Result: 12` |
| `operations` | `30` |
| `condition` | `20` |
| `loop` | `15` |
| `optimize` | код повернення `30` (`echo $?`) |
| `analyze` | `24` і `21` |

---

## 0. Прогноз: що робить CPU для `int result = a + b;`

1. Взяти значення `a` з місця, де воно зберігається (пам'ять), у внутрішню комірку процесора (регістр).
2. Взяти значення `b` і додати його до першого.
3. Записати суму туди, де зберігається `result`.

Тобто «завантажити → обчислити → зберегти». Саме це ми і побачили далі.

## 1. Завдання 1. Отримуємо Assembly (`arithmetic.c`)

Тіло `main` у Intel syntax (`-O0`, службові директиви прибрано):

```asm
_main:
    push  rbp
    mov   rbp, rsp
    sub   rsp, 16                     ; місце під локальні змінні
    mov   dword ptr [rbp - 4], 0      ; службова комірка під код повернення
    mov   dword ptr [rbp - 8], 5      ; int a = 5;
    mov   dword ptr [rbp - 12], 7     ; int b = 7;
    mov   eax, dword ptr [rbp - 8]    ; eax = a
    add   eax, dword ptr [rbp - 12]   ; eax = eax + b
    mov   dword ptr [rbp - 16], eax   ; result = eax
    mov   esi, dword ptr [rbp - 16]   ; 2-й аргумент printf = result
    lea   rdi, [rip + L_.str]         ; 1-й аргумент = адреса "Result: %d\n"
    mov   al, 0
    call  _printf
    xor   eax, eax                    ; return 0
    add   rsp, 16
    pop   rbp
    ret
```

Те саме в AT&T syntax (за замовчуванням) виглядає як `movl $5, -8(%rbp)`,
`addl -12(%rbp), %eax` — порядок операндів обернений (джерело, потім приймач),
є суфікси розміру (`l`, `q`) і префікси `%`/`$`.

Відповіді:

- **Чи кожному рядку C відповідає одна інструкція?** Ні. `int result = a + b;` — це три інструкції (`mov`, `add`, `mov`), `printf(...)` — чотири, а ще є пролог/епілог функції, яких у C немає взагалі.
- **Чи є змінні `a`, `b`, `result`?** Ні. Імена зникли, залишилися лише адреси на стеку: `[rbp - 8]` = `a`, `[rbp - 12]` = `b`, `[rbp - 16]` = `result`.
- **Скільки інструкцій у тілі `main`?** 17.
- **Чи є додавання?** Так: `add eax, dword ptr [rbp - 12]`.

## 2. Завдання 2. Арифметика (`operations.c`)

```asm
_calculate:
    push  rbp
    mov   rbp, rsp
    mov   dword ptr [rbp - 4], edi    ; a (1-й аргумент приходить в edi)
    mov   dword ptr [rbp - 8], esi    ; b (2-й аргумент приходить в esi)
    mov   eax, dword ptr [rbp - 4]    ; eax = a
    add   eax, dword ptr [rbp - 8]    ; eax += b        <-- a + b
    mov   dword ptr [rbp - 12], eax   ; result = eax
    mov   eax, dword ptr [rbp - 12]   ; значення, що повертається, -> eax
    pop   rbp
    ret
```

Регістри: `edi`, `esi` — аргументи; `eax` — робочий регістр і результат; `rbp`, `rsp` — кадр стеку.

| C | Основна Assembly-інструкція |
|---|---|
| `a + b` | `add  eax, dword ptr [rbp - 8]` |
| `a - b` | `sub  eax, dword ptr [rbp - 8]` |
| `a * b` | `imul eax, dword ptr [rbp - 8]` |

**Що змінилося?** Тільки одна інструкція — мнемоніка операції (`add` → `sub` → `imul`).
Завантаження операндів, збереження результату та повернення залишилися ідентичними.
Для множення знакових `int` використовується `imul` (signed multiply).

## 3. Завдання 3. `if` на машинному рівні (`condition.c`)

```asm
_max_value:
    push  rbp
    mov   rbp, rsp
    mov   dword ptr [rbp - 8], edi    ; a
    mov   dword ptr [rbp - 12], esi   ; b
    mov   eax, dword ptr [rbp - 8]
    cmp   eax, dword ptr [rbp - 12]   ; порівняти a і b
    jle   LBB0_2                      ; якщо a <= b -> гілка else
    mov   eax, dword ptr [rbp - 8]    ; then: значення = a
    mov   dword ptr [rbp - 4], eax
    jmp   LBB0_3                      ; перестрибнути через else
LBB0_2:
    mov   eax, dword ptr [rbp - 12]   ; else: значення = b
    mov   dword ptr [rbp - 4], eax
LBB0_3:
    mov   eax, dword ptr [rbp - 4]    ; результат у eax
    pop   rbp
    ret
```

```
C                         Assembly

if (a > b)          →     cmp eax, [b] ; jle LBB0_2   (умову інвертовано: стрибок, якщо НЕ a > b)
return a            →     mov eax, [a] ; mov [rbp-4], eax ; jmp LBB0_3
else                →     мітка LBB0_2:
return b            →     mov eax, [b] ; mov [rbp-4], eax  → LBB0_3: mov eax,[rbp-4] ; ret
```

**Чи існує машинна інструкція `IF`?** Ні. Процесор реалізує `if` двома кроками:

1. `cmp` віднімає один операнд від іншого, результат не зберігає, а лише виставляє прапорці в регістрі `RFLAGS` (ZF, SF, OF, CF).
2. Умовний перехід (`jle`, `jg`, `je`, `jne`...) дивиться на прапорці і або змінює `rip` (адресу наступної інструкції) на мітку, або дозволяє виконуватися наступній інструкції.

Компілятор зазвичай інвертує умову (`a > b` → `jle`), щоб гілка `then` йшла
одразу за перевіркою, а в кінці `then` ставить безумовний `jmp` через `else`.

## 4. Завдання 4. Цикл (`loop.c`)

```asm
_sum_to:
    push  rbp
    mov   rbp, rsp
    mov   dword ptr [rbp - 4], edi    ; n
    mov   dword ptr [rbp - 8], 0      ; sum = 0          <- ініціалізація
    mov   dword ptr [rbp - 12], 1     ; i = 1            <- ініціалізація
LBB0_1:                               ; заголовок циклу
    mov   eax, dword ptr [rbp - 12]
    cmp   eax, dword ptr [rbp - 4]    ; i ? n            <- порівняння
    jg    LBB0_4                      ; якщо i > n -> вихід   <- умовний перехід
    mov   eax, dword ptr [rbp - 12]   ; тіло: sum += i
    add   eax, dword ptr [rbp - 8]
    mov   dword ptr [rbp - 8], eax
    mov   eax, dword ptr [rbp - 12]   ; i++              <- зміна i
    add   eax, 1
    mov   dword ptr [rbp - 12], eax
    jmp   LBB0_1                      ; назад до перевірки  <- jump back
LBB0_4:
    mov   eax, dword ptr [rbp - 8]    ; return sum
    pop   rbp
    ret
```

- **Порівняння:** `cmp eax, dword ptr [rbp - 4]`.
- **Переходи:** `jg LBB0_4` (умовний вихід) і `jmp LBB0_1` (безумовний повтор).
- **Чи є поняття `for`?** Ні. Є лише мітки, `cmp` та стрибки. `for`, `while`, `do-while` компілюються в ту саму схему.
- **Як CPU знає, що треба повторити?** Він нічого не «знає» про цикл: просто виконує `jmp LBB0_1`, який повертає `rip` на перевірку. Цикл припиняється, коли `cmp` виставить прапорці так, що `jg` спрацює (i > n), і керування перейде за межі циклу.

## 5. Завдання 5. Виклик функції (`operations.c`)

```asm
_main:
    ...
    mov   edi, 10                     ; 1-й аргумент
    mov   esi, 20                     ; 2-й аргумент
    call  _calculate                  ; <- виклик
    mov   dword ptr [rbp - 8], eax    ; value = результат з eax
```

- **Виклик:** `call _calculate` у `main` (адреса `0x1000004a9`, див. нижче).
- **Початок `calculate`:** мітка `_calculate:` (адреса `0x100000470`), перша інструкція `push rbp`.
- **Кінець:** `pop rbp` + `ret` (адреса `ret` — `0x100000487`).
- **Результат:** у регістрі `eax` (за System V AMD64 ABI ціле значення повертається в `eax`/`rax`).

**Чому після `call` треба знати, куди повернутися?** Функцію можна викликати з
багатьох місць, тому вона сама не знає, куди повертатися. `call` перед стрибком
кладе на стек адресу наступної інструкції (return address, тут `0x1000004ae`),
а `ret` знімає її зі стеку і переходить туди. Це тема наступної лабораторної про стек.

## 6–7. Завдання 6–7. Machine code (`objdump -d -M intel operations`)

```
0000000100000470 <_calculate>:
100000470: 55                    push  rbp
100000471: 48 89 e5              mov   rbp, rsp
100000474: 89 7d fc              mov   dword ptr [rbp - 0x4], edi
100000477: 89 75 f8              mov   dword ptr [rbp - 0x8], esi
10000047a: 8b 45 fc              mov   eax, dword ptr [rbp - 0x4]
10000047d: 03 45 f8              add   eax, dword ptr [rbp - 0x8]
100000480: 89 45 f4              mov   dword ptr [rbp - 0xc], eax
100000483: 8b 45 f4              mov   eax, dword ptr [rbp - 0xc]
100000486: 5d                    pop   rbp
100000487: c3                    ret
...
1000004a9: e8 c2 ff ff ff        call  0x100000470 <_calculate>
```

| Address | Machine-code bytes | Assembly |
|---|---|---|
| `0x10000047d` | `03 45 f8` | `add eax, dword ptr [rbp - 0x8]` |
| `0x10000049f` | `bf 0a 00 00 00` | `mov edi, 0xa` |
| `0x1000004a9` | `e8 c2 ff ff ff` | `call 0x100000470 <_calculate>` |
| `0x100000487` | `c3` | `ret` |

Розбір кількох байтів:
- `bf 0a 00 00 00`: `bf` = «mov у edi», далі число 10 у little-endian (як у лабораторній 1).
- `e8 c2 ff ff ff`: `e8` = `call`, далі зсув `0xffffffc2` = −62. Наступна інструкція на `0x1000004ae`, і `0x1000004ae − 62 = 0x100000470`, тобто початок `calculate`.

Відповіді:

- **Що зберігається у файлі?** Machine code, тобто байти. Тексту Assembly у виконуваному файлі немає.
- **Навіщо `objdump` показує Assembly?** Він *дизасемблює*: декодує байти назад у мнемоніки, щоб людина могла їх прочитати.
- **Чи однакова довжина інструкцій?** Ні, x86-64 має змінну довжину: `c3` — 1 байт, `03 45 f8` — 3, `e8 ...` — 5, `c7 45 fc 00 00 00 00` — 7 (максимум — 15 байтів).
- **Чому Assembly зручніший?** Мнемоніки (`add`, `cmp`) та назви регістрів читаються людиною, а байти треба декодувати за таблицями опкодів; до того ж межі інструкцій у байтах не видно.

## 8. Завдання 8. `-O0` vs `-O2` (`operations.c`)

`-O2`:

```asm
_calculate:
    push  rbp
    mov   rbp, rsp
    lea   eax, [rdi + rsi]      ; a + b одразу в регістрах, без стеку
    pop   rbp
    ret
_main:
    push  rbp
    mov   rbp, rsp
    lea   rdi, [rip + L_.str]
    mov   esi, 30               ; calculate(10, 20) обчислено під час компіляції
    xor   eax, eax
    call  _printf
    xor   eax, eax
    pop   rbp
    ret
```

| | `-O0` | `-O2` |
|---|---|---|
| `calculate` | 10 інструкцій, аргументи копіюються на стек і назад | 5 інструкцій, усе в регістрах, `add` замінено на `lea` |
| виклик у `main` | `call _calculate` | виклику немає: функцію вбудовано (inlining), підставлено `30` |
| змінна `value` | комірка `[rbp - 8]` | зникла |

Висновок: C-код не має єдиного Assembly-представлення. Оптимізатор прибирає
зайві звернення до пам'яті, використовує регістри, вбудовує функції та обчислює
константи. Функцію `calculate` при цьому залишено, бо вона глобальна (`extern`) і
її можуть викликати з інших файлів.

## 9. Завдання 9. Прогноз: `return 10 + 20;`

Прогноз: **варіант B** — компілятор одразу поверне 30.

Результат:

```asm
; -O0                          ; -O2
_answer:                       _answer:
    mov  eax, 30                   mov  eax, 30
    ret                            ret
_main:                         _main:
    ...                            mov  eax, 30     ; call зник: answer() вбудовано
    call _answer                   ret
```

Цікаво, що навіть із `-O0` вираз `10 + 20` уже згорнуто до `30` (constant folding
для виразів із самих констант робить фронтенд компілятора). Різниця `-O2` у тому,
що зник ще й `call _answer` у `main`.

**Чому так можна?** Стандарт C вимагає зберегти лише *спостережувану поведінку*
програми (правило *as-if*): вивід, код повернення, звернення до `volatile`.
`10 + 20` завжди дорівнює 30 і не має побічних ефектів, тому заміна на константу
не змінює нічого, що можна помітити ззовні.

## 10. Фінальне завдання (`analyze.c`)

```c
int weighted_sum(int a, int b, int steps)
{
    int result = 0;
    for (int k = 1; k <= steps; k++) {
        if (a > b) {
            result += a * k;
        } else {
            result += b - a;
        }
    }
    return result;
}
```

Є: окрема функція, три параметри, арифметика (`*`, `-`, `+=`), `if/else`, цикл, повернення.
`weighted_sum(4, 3, 3)` = 4·1 + 4·2 + 4·3 = **24**; `weighted_sum(2, 9, 3)` = 3·(9 − 2) = **21**.

`objdump -d -M intel analyze`:

```
0000000100000470 <_weighted_sum>:
100000470: 55                    push  rbp
100000471: 48 89 e5              mov   rbp, rsp
100000474: 89 7d fc              mov   dword ptr [rbp - 0x4], edi     ; a
100000477: 89 75 f8              mov   dword ptr [rbp - 0x8], esi     ; b
10000047a: 89 55 f4              mov   dword ptr [rbp - 0xc], edx     ; steps
10000047d: c7 45 f0 00 00 00 00  mov   dword ptr [rbp - 0x10], 0x0    ; result = 0
100000484: c7 45 ec 01 00 00 00  mov   dword ptr [rbp - 0x14], 0x1    ; k = 1
10000048b: 8b 45 ec              mov   eax, dword ptr [rbp - 0x14]    ; <- початок циклу
10000048e: 3b 45 f4              cmp   eax, dword ptr [rbp - 0xc]     ; k ? steps
100000491: 7f 30                 jg    0x1000004c3                    ; k > steps -> вихід
100000493: 8b 45 fc              mov   eax, dword ptr [rbp - 0x4]
100000496: 3b 45 f8              cmp   eax, dword ptr [rbp - 0x8]     ; a ? b
100000499: 7e 0f                 jle   0x1000004aa                    ; a <= b -> else
10000049b: 8b 45 fc              mov   eax, dword ptr [rbp - 0x4]
10000049e: 0f af 45 ec           imul  eax, dword ptr [rbp - 0x14]    ; a * k
1000004a2: 03 45 f0              add   eax, dword ptr [rbp - 0x10]    ; + result
1000004a5: 89 45 f0              mov   dword ptr [rbp - 0x10], eax
1000004a8: eb 0c                 jmp   0x1000004b6                    ; обійти else
1000004aa: 8b 45 f8              mov   eax, dword ptr [rbp - 0x8]     ; else:
1000004ad: 2b 45 fc              sub   eax, dword ptr [rbp - 0x4]     ; b - a
1000004b0: 03 45 f0              add   eax, dword ptr [rbp - 0x10]
1000004b3: 89 45 f0              mov   dword ptr [rbp - 0x10], eax
1000004b6: eb 00                 jmp   0x1000004b8
1000004b8: 8b 45 ec              mov   eax, dword ptr [rbp - 0x14]
1000004bb: 83 c0 01              add   eax, 0x1                       ; k++
1000004be: 89 45 ec              mov   dword ptr [rbp - 0x14], eax
1000004c1: eb c8                 jmp   0x10000048b                    ; назад до перевірки
1000004c3: 8b 45 f0              mov   eax, dword ptr [rbp - 0x10]    ; return result
1000004c6: 5d                    pop   rbp
1000004c7: c3                    ret
...
1000004eb: e8 80 ff ff ff        call  0x100000470 <_weighted_sum>    ; у main
```

Знайдено:

| Що | Де |
|---|---|
| арифметика | `imul` (0x10000049e), `sub` (0x1000004ad), `add` (0x1000004a2, 0x1000004bb) |
| comparison | `cmp` для циклу (0x10000048e) та для `if` (0x100000496) |
| conditional jump | `jg` (0x100000491), `jle` (0x100000499) |
| цикл | від 0x10000048b до зворотного `jmp` на 0x1000004c1 |
| call | `call _weighted_sum` у `main` (0x1000004eb), `call _printf` |
| ret | 0x1000004c7 |

Три ланцюжки C → Assembly → machine code:

```
C:        result += a * k;
Assembly: imul eax, dword ptr [rbp - 0x14]
Machine:  0f af 45 ec

C:        if (a > b)
Assembly: cmp eax, dword ptr [rbp - 0x8]   ;   jle 0x1000004aa
Machine:  3b 45 f8                          ;   7e 0f

C:        k++   (та повернення на початок for)
Assembly: add eax, 0x1                      ;   jmp 0x10000048b
Machine:  83 c0 01                          ;   eb c8
```

`eb c8`: `eb` = короткий `jmp`, `c8` = −56; `0x1000004c3 − 56 = 0x10000048b`, тобто початок циклу.
Зверніть увагу, що `jmp` у машинному коді зберігає не адресу, а *відстань* до неї.

## 11. Контрольні питання

1. **ISA** (Instruction Set Architecture) — домовленість між програмним забезпеченням і процесором: набір інструкцій, регістрів, режимів адресації та способів кодування в байти. Приклади: x86-64, ARM64, RISC-V.
2. **Чому CPU не виконує C?** Процесор декодує лише байти своєї ISA. C — текст для людини, з типами, змінними та структурними конструкціями, яких в «залізі» немає; його треба перекласти (скомпілювати).
3. **Assembly vs machine code:** machine code — двійкові байти, які виконує CPU; Assembly — текстовий, людиночитаний запис тих самих інструкцій (майже 1:1), плюс мітки та директиви для асемблера.
4. **`-S`** зупиняє GCC після генерації Assembly і записує `.s`-файл, без асемблювання та лінкування.
5. **`-O0`** вимикає оптимізації, тож код прямо відповідає рядкам C: кожна змінна живе у пам'яті, нічого не прибрано і не переставлено. Так легше співвідносити C і Assembly.
6. **Operand** — те, над чим виконується інструкція: регістр (`eax`), безпосереднє значення (`5`) чи комірка пам'яті (`[rbp - 8]`).
7. **`mov`** копіює дані: регістр ↔ регістр, пам'ять ↔ регістр, константа → регістр/пам'ять.
8. **`cmp`** віднімає операнди без збереження результату й виставляє прапорці, які потім читає умовний перехід.
9. **`if`** = `cmp` + умовний перехід на гілку `else` (часто з інвертованою умовою) + `jmp` через `else` наприкінці гілки `then`.
10. **Цикл** = мітка + `cmp` + умовний вихід + тіло + зміна лічильника + `jmp` назад до мітки.
11. **`call`** кладе адресу повернення на стек і переходить на початок функції.
12. **`ret`** знімає адресу повернення зі стеку і переходить туди, продовжуючи виконання після `call`.
13. **Чому рядок C ≠ одна інструкція:** CPU виконує лише прості дії (завантажити, обчислити, зберегти), а один рядок C поєднує кілька таких дій; з іншого боку, оптимізатор може злити кілька рядків в одну інструкцію або прибрати їх зовсім.
14. **`objdump -d`** дизасемблює виконувані секції файлу: показує адресу, байти machine code та їхній Assembly-запис.
15. **`-O0` vs `-O2`:** з `-O2` компілятор тримає значення в регістрах, прибирає зайві копії, вбудовує функції, згортає константи та переставляє інструкції. Програма робить те саме, але код інший і коротший.
16. **Чи може компілятор видалити код?** Так, якщо це не змінює спостережуваної поведінки (as-if): невикористані обчислення, недосяжний код (`if (0)`), обчислення з відомим результатом, функції без побічних ефектів, результат яких ігнорується, а також код, що спирається на undefined behavior. Не можна прибирати ввід/вивід, звернення до `volatile` та інші побічні ефекти.

## Висновок

Процесор не виконує C: він виконує послідовність простих машинних інструкцій,
закодованих байтами. Змінні перетворюються на адреси та регістри, арифметика — на
`add`/`sub`/`imul`, `if` і цикли — на `cmp` та умовні/безумовні переходи, а
функції — на пару `call`/`ret` і домовленість, у яких регістрах передаються
аргументи (`edi`, `esi`, `edx`) і результат (`eax`). Assembly — це лише
читабельна форма machine code, а `objdump` дозволяє побачити обидві. Один і той
самий C-код дає дуже різний Assembly залежно від оптимізації: при `-O2`
компілятор може обчислити результат заздалегідь і взагалі прибрати виклики функцій.
