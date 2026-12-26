# Matemática avançada — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Dar ao `math` funções de vetores, matrizes, ruído, curvas, estatística e inteiros, iguais em todos os sistemas.

**Architecture:** Um arquivo novo, `src/advanced_math.cpp`, acrescenta métodos ao objeto `math` que `register_math` (em `src/natives.cpp`) já cria. Vetores e matrizes são `ArrayObject` comuns. Nada muda na linguagem.

**Tech Stack:** C++17, biblioteca padrão.

**Spec:** `docs/superpowers/specs/2026-12-24-matematica-design.md`

## Global Constraints

- As funções atuais de `math` não mudam de resultado; `Min` e `Max` só ganham a forma com uma lista.
- As funções devolvem arrays novos e nunca mudam os que receberam.
- Só com inteiros, o resultado continua inteiro nas funções que a spec lista; fora de 32 bits, vira float.
- Erros começam com o nome da função (`math.Dot …`), em inglês, como os atuais.
- Sem dependência nova e sem `<random>`, `<fstream>` ou `<sstream>`: distribuições mudam entre sistemas, e streams pesam no app.
- O APK do MindStone (hoje 13.345.365 bytes) e o jogo gerado crescem no máximo 200 KB cada.
- Comentários do código em inglês; documentação em português.
- Nunca pular ou desativar um teste para passar. Commits no branch `ccr-9d1e4b4a-0lqron`, com autor Claude e os trailers da sessão.

## Como verificar

| Nome | Comando | Passa quando |
|---|---|---|
| **MATH** | `cmake --build build -j4 --target test_math && ./build/test_math` | `math: all tests passed` |
| **MOTOR** | `cmake -S . -B build && cmake --build build -j4 && (cd build && ctest -j4 --output-on-failure)` | `100% tests passed`, com `math` na lista |
| **CI** | dispatch de `ci.yml` e `android.yml` no branch | os 14 sistemas e os 3 emuladores com `success` |

## Review Focus

1. Texto, `null` ou tamanhos diferentes numa lista: erro que diz a função e o motivo, sem travar (Task 2).
2. O array passado para uma função é usado depois: continua igual (Task 2).
3. Ruído em coordenadas negativas, enormes ou `NaN`: valor entre -1 e 1, sem salto no zero (Task 3).
4. Vetor zero, matriz sem inversa, lista vazia, `a = b` em `InverseLerp`: resultado definido ou erro claro, nunca `nan` (Tasks 1, 2 e 4).
5. Listas de Lua com inteiros: mesmos resultados que em StoneScript (Task 5).

## File Structure

| Arquivo | Papel |
|---|---|
| `src/advanced_math.cpp` | todas as funções novas |
| `include/stone/natives.hpp` | declara `void add_advanced_math(HostObject& math);` |
| `src/natives.cpp` | chama `add_advanced_math(*m)` no fim de `register_math`; `Min`/`Max` com lista |
| `tests/test_math.cpp` | teste `math` do ctest |
| `CMakeLists.txt` | os dois arquivos novos |

StoneScript não aceita `1e30`: números grandes vão por extenso ou com `math.Pow`. Nos testes, `show(expr)` devolve o texto de `>@expr@` ou `"ERROR: …"`, e `num(expr)` devolve o `double` da expressão. `near(a, b)` aceita diferença de `1e-9`.

---

### Task 1: Números e ângulos

**Files:** Create `src/advanced_math.cpp`, `tests/test_math.cpp`; Modify `include/stone/natives.hpp`, `src/natives.cpp`, `CMakeLists.txt`

**Interfaces:**
- Produces: `add_advanced_math(HostObject&)`; em `advanced_math.cpp`, no namespace anônimo: `Value number_like(double d, bool keep_int)` e `bool all_int(Interpreter&, const Args&)`, movidas de `natives.cpp` para `natives.hpp`/`natives.cpp` como funções do namespace `stone`. Em `test_math.cpp`: `show`, `num`, `near`.

- [ ] **Step 1:** Teste `numbers`:

```cpp
CHECK(near(num("math.Sinh(1)"), 1.1752011936438014));
CHECK(near(num("math.Cosh(1)"), 1.5430806348152437));
CHECK(near(num("math.Tanh(1)"), 0.7615941559557649));
CHECK(near(num("math.Asinh(1)"), 0.881373587019543));
CHECK(near(num("math.Acosh(2)"), 1.3169578969248166));
CHECK(near(num("math.Atanh(0.5)"), 0.5493061443340548));
CHECK_EQ(show("math.Hypot(3, 4)"), "5");
CHECK_EQ(show("math.Mod(-1, 10)"), "9");
CHECK_EQ(show("math.Mod(1, -10)"), "-9");
CHECK_EQ(show("math.Mod(-0.5, 2)"), "1.5");
CHECK_EQ(show("Type(math.Mod(7, 3))"), "int");
CHECK(show("math.Mod(1, 0)").find("math.Mod") != std::string::npos);
CHECK_EQ(show("math.Fract(-0.25)"), "0.75");
CHECK_EQ(show("math.InverseLerp(10, 20, 15)"), "0.5");
CHECK_EQ(show("math.InverseLerp(5, 5, 7)"), "0");
CHECK_EQ(show("math.Remap(5, 0, 10, 100, 200)"), "150");
CHECK_EQ(show("math.Remap(5, 3, 3, 100, 200)"), "100");
CHECK_EQ(show("math.MoveTowards(0, 10, 3)"), "3");
CHECK_EQ(show("math.MoveTowards(9, 10, 3)"), "10");
CHECK_EQ(show("math.MoveTowards(0, -10, 3)"), "-3");
```

- [ ] **Step 2:** Teste `angles`: de 350° a 10° são 20°, não -340°.

```cpp
CHECK_EQ(show("math.RoundToInt(math.ToDeg(math.DeltaAngle(math.ToRad(350), math.ToRad(10))))"), "20");
CHECK_EQ(show("math.RoundToInt(math.ToDeg(math.DeltaAngle(math.ToRad(10), math.ToRad(350))))"), "-20");
CHECK_EQ(show("math.RoundToInt(math.ToDeg(math.LerpAngle(math.ToRad(350), math.ToRad(10), 0.5)))"), "360");
```

- [ ] **Step 3:** Rodar **MATH**. Esperado: falha, com `ERROR:` nos valores (as funções não existem).
- [ ] **Step 4:** Implementar. `Mod` é `fmod` mais o divisor quando os sinais diferem; se o resultado arredondar para o próprio divisor, é 0. `Fract` é `x - floor(x)`. `DeltaAngle` fica em (-π, π].
- [ ] **Step 5:** Rodar **MATH** e **MOTOR**. Esperado: tudo passa.
- [ ] **Step 6:** Commit `math: funções de números e ângulos`

### Task 2: Vetores e matrizes

**Files:** Modify `src/advanced_math.cpp`, `tests/test_math.cpp`

**Interfaces:**
- Consumes: `number_like`, `show`, `num`, `near`.
- Produces: `struct Numbers { std::vector<double> v; bool ints; };`, `Numbers numbers(Interpreter&, const Value&, const char* name, SourceLoc)` (erro se não for array ou se um item não for número) e `Value to_array(const std::vector<double>&, bool ints)`.

- [ ] **Step 1:** Teste `vectors`:

```cpp
CHECK_EQ(show("math.Add([1, 2], [3, 4])"), "[4, 6]");
CHECK_EQ(show("math.Sub([1, 2], [3, 4])"), "[-2, -2]");
CHECK_EQ(show("math.Scale([1, 2], 3)"), "[3, 6]");
CHECK_EQ(show("math.Dot([1, 2, 3], [4, 5, 6])"), "32");
CHECK_EQ(show("Type(math.Dot([1, 2], [3, 4]))"), "int");
CHECK_EQ(show("math.Dot([2147483647, 1], [2, 0]) > 4000000000.0"), "true");
CHECK_EQ(show("math.Cross([1, 0], [0, 1])"), "1");
CHECK_EQ(show("math.Cross([1, 0, 0], [0, 1, 0])"), "[0, 0, 1]");
CHECK_EQ(show("math.Length([3, 4])"), "5");
CHECK_EQ(show("math.Distance([1, 1], [4, 5])"), "5");
CHECK_EQ(show("math.Distance(1, 1, 4, 5)"), "5");
CHECK_EQ(show("math.Normalize([3, 4])"), "[0.6, 0.8]");
CHECK_EQ(show("math.Normalize([0, 0])"), "[0, 0]");
CHECK(near(num("math.Angle([1, 0], [0, 2])"), 1.5707963267948966));
CHECK_EQ(show("math.Angle([0, 0], [1, 0])"), "0");
CHECK(near(num("math.Rotate([1, 0], math.pi / 2)[1]"), 1));
```

- [ ] **Step 2:** Teste `vectors_refuse_what_makes_no_sense`: cada mensagem contém o nome da função e o trecho indicado: `math.Dot([1, "a"], [1, 2])` → `string`; `math.Add([1], [1, 2])` → `1 and 2`; `math.Dot(1, 2)` → `array`; `math.Cross([1], [2])` → `2 or 3`; `math.Add([null], [1])` → `null`.
- [ ] **Step 3:** Teste `arguments_stay_the_same`: `var a = [3, 4]`, depois `math.Normalize(a)`, `math.Scale(a, 2)` e `math.Add(a, a)`; `>@a@` ainda é `[3, 4]`. O mesmo com `var m = [[2, 0], [0, 4]]` depois de `Transpose`, `Inverse` e `Det`.
- [ ] **Step 4:** Teste `matrices`:

```cpp
CHECK_EQ(show("math.Identity(2)"), "[[1, 0], [0, 1]]");
CHECK_EQ(show("math.Transpose([[1, 2, 3], [4, 5, 6]])"), "[[1, 4], [2, 5], [3, 6]]");
CHECK_EQ(show("math.MatMul([[1, 2], [3, 4]], [[5, 6], [7, 8]])"), "[[19, 22], [43, 50]]");
CHECK_EQ(show("math.MatMul([[1, 2], [3, 4]], [5, 6])"), "[17, 39]");
CHECK_EQ(show("math.Det([[1, 2], [3, 4]])"), "-2");
CHECK_EQ(show("Type(math.Det([[1, 2], [3, 4]]))"), "int");
CHECK_EQ(show("math.Det([[0, 1], [1, 0]])"), "-1");
CHECK_EQ(show("math.Inverse([[2, 0], [0, 4]])"), "[[0.5, 0], [0, 0.25]]");
CHECK_EQ(show("math.Inverse([[1, 2], [2, 4]])"), "null");
```

  Erros: linhas de tamanhos diferentes, `Det` de matriz não quadrada, `MatMul` de tamanhos que não combinam, `Identity(0)` e `Identity(257)` (o máximo é 256).
- [ ] **Step 5:** Rodar **MATH**. Esperado: falha.
- [ ] **Step 6:** Implementar. `Det` e `Inverse` usam eliminação de Gauss com pivô parcial em `double`; um pivô menor que `1e-12` vezes o maior valor absoluto da matriz conta como zero. `Det` de uma matriz de inteiros é arredondado e vira inteiro se couber. O cosseno em `Angle` é limitado a [-1, 1] antes do `acos`.
- [ ] **Step 7:** Rodar **MATH** e **MOTOR**. Esperado: tudo passa.
- [ ] **Step 8:** Commit `math: vetores e matrizes`

### Task 3: Ruído e curvas

**Files:** Modify `src/advanced_math.cpp`, `tests/test_math.cpp`

**Interfaces:**
- Consumes: `Numbers numbers(…)`, `to_array(…)`.

- [ ] **Step 1:** Teste `noise`, chamando pelo script: `Noise(3)`, `Noise(3, -2)` e `Noise(3, -2, 5)` são 0; em 10.000 pontos de -50 a 50, com passo 0,37, `Noise` e `Fractal(x, y, 5)` ficam em [-1, 1], há valores acima de 0,3 e abaixo de -0,3, e a mesma coordenada dá o mesmo valor; de `x = -0.001` a `0.001` a diferença é menor que 0,01; `Noise(math.Pow(10, 30))` e `Noise(math.Sqrt(-1))` são 0. `Fractal(1, 1, 0)` e `Fractal(1, 1, 17)` são erro.
- [ ] **Step 2:** Implementar o ruído e só então fixar três valores de `Noise` (1D, 2D e 3D), com tolerância `1e-9`: são eles que provam, na CI, que o mapa é igual nos 14 sistemas. Ruído de gradiente (Perlin), com `t³(6t² - 15t + 10)` e o gradiente escolhido por esta mistura de inteiros:

```cpp
std::uint32_t mix(std::uint32_t x, std::uint32_t y, std::uint32_t z) {
    std::uint32_t h = x * 0x8da6b343u ^ y * 0xd8163841u ^ z * 0xcb1ab31fu;
    h = (h ^ (h >> 16)) * 0x7feb352du;
    h = (h ^ (h >> 15)) * 0x846ca68bu;
    return h ^ (h >> 16);
}
```

  Coordenadas passam por `fmod(x, 2147483648.0)` antes de virar inteiros; valores não finitos dão 0. O resultado é escalado e limitado a [-1, 1]. `Fractal` dobra a frequência e divide a amplitude por 2 a cada oitava, e divide a soma pelo total das amplitudes.
- [ ] **Step 3:** Teste `curves`, visto falhar antes do passo 4:

```cpp
CHECK_EQ(show("math.Ease(\"linear\", 0.3)"), "0.3");
CHECK_EQ(show("math.Ease(\"inQuad\", 0.5)"), "0.25");
CHECK_EQ(show("math.Ease(\"outQuad\", 0.5)"), "0.75");
CHECK_EQ(show("math.Ease(\"inOutCubic\", 0.25)"), "0.0625");
CHECK(near(num("math.Ease(\"inSine\", 0.5)"), 0.2928932188134524));
CHECK_EQ(show("math.Ease(\"outExpo\", 0.5)"), "0.96875");
CHECK(near(num("math.Ease(\"inBack\", 0.5)"), -0.0876975));
CHECK(near(num("math.Ease(\"outElastic\", 0.1)"), 1.25));
CHECK_EQ(show("math.Ease(\"OUTBOUNCE\", 0.5)"), "0.765625");
CHECK_EQ(show("math.SmoothStep(0, 10, 5)"), "0.5");
CHECK_EQ(show("math.SmoothStep(3, 3, 5)"), "1");
CHECK_EQ(show("math.Bezier([0, 10], 0.5)"), "5");
CHECK_EQ(show("math.Bezier([[0, 0], [10, 20], [20, 0]], 0.5)"), "[10, 10]");
CHECK_EQ(show("math.Spline([0, 5, 3], 0.5)"), "5");
CHECK_EQ(show("math.Spline([0, 10, 20, 30], 0.5)"), "15");
CHECK_EQ(show("math.Spline([[0, 0], [4, 2]], 1)"), "[4, 2]");
```

  As 22 curvas valem 0 em `t = 0` e em `t = -1`, e 1 em `t = 1` e em `t = 2`. Erros: `Ease("pulo", 0)` cita `pulo`; `Bezier([], 0)`; pontos misturando números e vetores.
- [ ] **Step 4:** Implementar as curvas. `out(t) = 1 - in(1 - t)` e `inOut` junta metade de cada, para todas as famílias. `Back` usa 1,70158; `Elastic` usa período 0,3. `Bezier` é de Casteljau; `Spline` é Catmull-Rom com as pontas repetidas.
- [ ] **Step 5:** Rodar **MATH** e **MOTOR**. Esperado: tudo passa.
- [ ] **Step 6:** Commit `math: ruído e curvas`

### Task 4: Estatística e inteiros

**Files:** Modify `src/advanced_math.cpp`, `src/natives.cpp`, `tests/test_math.cpp`

**Interfaces:**
- Consumes: `Numbers numbers(…)`, `number_like`. `Min` e `Max` com um argumento só ficam em `natives.cpp` e usam `numbers`, que passa para `natives.hpp`.

- [ ] **Step 1:** Teste `statistics`:

```cpp
CHECK_EQ(show("math.Sum([1, 2, 3])"), "6");
CHECK_EQ(show("math.Sum([])"), "0");
CHECK_EQ(show("math.Sum([2147483647, 1]) > 2147483647.0"), "true");
CHECK_EQ(show("math.Mean([1, 2])"), "1.5");
CHECK_EQ(show("math.Median([3, 1, 2])"), "2");
CHECK_EQ(show("math.Median([3, 1, 2, 10])"), "2.5");
CHECK_EQ(show("math.Variance([2, 4, 4, 4, 5, 5, 7, 9])"), "4");
CHECK_EQ(show("math.StdDev([2, 4, 4, 4, 5, 5, 7, 9])"), "2");
CHECK_EQ(show("math.Max([3, 9, 4])"), "9");
CHECK_EQ(show("math.Min([3, 9, 4])"), "3");
CHECK_EQ(show("math.Max(3, 10)"), "10");
```

  `Mean`, `Median`, `Variance`, `StdDev`, `Min` e `Max` de `[]` dão erro com `empty`. `math.Max(3)` diz que espera uma lista ou dois números. `Median` não reordena a lista recebida.
- [ ] **Step 2:** Teste `integers`: `Gcd(12, 18)` é 6, `Gcd(-12, 18)` é 6, `Gcd(0, 0)` é 0, `Lcm(4, 6)` é 12, `Lcm(0, 5)` é 0, `Lcm(2147483647, 2147483646) > 4600000000000000000.0` é verdadeiro. `IsPrime`: 2, 97 e 2147483647 sim; -7, 0, 1, 91 e 2147483646 não. `IsPrime(7.5)`, `Gcd(math.Pow(10, 20), 2)` e `IsPrime("7")` são erro com `integer`; `IsPrime(7.0)` é verdadeiro.
- [ ] **Step 3:** Rodar **MATH**. Esperado: falha.
- [ ] **Step 4:** Implementar. `Gcd` e `Lcm` calculam em 64 bits.
- [ ] **Step 5:** Rodar **MATH** e **MOTOR**. Esperado: tudo passa.
- [ ] **Step 6:** Commit `math: estatística e inteiros`

### Task 5: Lua, documentação e todos os sistemas

**Files:** Modify `tests/test_lua.cpp`, `docs/SPEC.md`, `README.md`; Create `examples/ilha.ss`

- [ ] **Step 1:** Em `test_lua.cpp`: `stone.math.Dot({1, 2}, {3, 4})` é 11 e `stone.math.Normalize({3, 4})[1]` é 0.6, chamados com `lua.Eval`. Deve passar sem código novo; se falhar, a correção é na ponte de Lua.
- [ ] **Step 2:** `examples/ilha.ss`: um mapa de ilha com `Fractal`, que se move com as setas ou arrastando o dedo, e um título que entra com `Ease("outBounce", …)`. Rodar `./build/mindstone --window --frames 60 --screenshot ARQ.bmp examples/ilha.ss` com `SDL_VIDEODRIVER=dummy SDL_RENDER_DRIVER=software`, sem erros, e ver a imagem.
- [ ] **Step 3:** `docs/SPEC.md`: tirar o `math` da tabela da seção 14 para uma seção 14.2, com uma linha por função nova (assinatura, o que devolve, exemplo) e as regras da spec. `README.md`: uma linha sobre as funções e o exemplo.
- [ ] **Step 4:** Rodar os testes com ASan e UBSan, **MOTOR** e **CI**. Esperado: tudo passa, inclusive os três valores fixos do ruído nos 14 sistemas.
- [ ] **Step 5:** Comparar o tamanho do APK e do jogo gerado com os da execução 51662830570. Esperado: até 200 KB a mais em cada.
- [ ] **Step 6:** Commit `docs: matemática avançada`; depois, a revisão final do branch.
