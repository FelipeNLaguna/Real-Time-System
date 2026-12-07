# Projeto final — conceitos e decisões de projeto

Registro das perguntas de preparação (sessões de 01/12/2026) antes do PRJ-01.
Enunciado: [`prj.pdf`](prj.pdf). Estado e roadmap: [`prj-session-notes.md`](prj-session-notes.md).

---

## 1. Modelo e linearização

- `u = [v ω]ᵀ`: `u₁ = v` (velocidade linear, m/s) e `u₂ = ω` (velocidade angular, rad/s).
- A eq. (2) tem a forma `u̇ = f(u) + F·τ`, com:
  - `f(u) = [0,00431·u₂² ; 0,18510·u₁·u₂]`;
  - `F = [[17,7807, 17,7807], [−14,3839, 14,3839]]`.
- `det F = a·d − b·c = 17,7807·14,3839 + 17,7807·14,3839 ≈ 511,51 ≠ 0`, então **F⁻¹ existe**.
  - Se `det F = 0`, as linhas seriam proporcionais e não daria para comandar `v` e `ω` de
    forma **independente**.
  - Leitura física: a 1ª linha é a soma dos torques das rodas e a 2ª é a diferença entre eles.
- Com `τ = F⁻¹(v − f(u))` (eq. 4), sobra `u̇ = v` (eq. 5). Cada componente vira um
  integrador `Gᵢ(s) = 1/s`, desacoplado do outro.

## 2. Controladores PI (eq. 6)

- O `i` é um **índice** (1 ou 2), não uma variável. A eq. (6) descreve **dois PI iguais**:
  - `i = 1` é a tarefa (d): gera `v₁` a partir de `e₁ = u_r1 − u₁`;
  - `i = 2` é a tarefa (e): gera `v₂` a partir de `e₂ = u_r2 − u₂`.
- Os ganhos são iguais nos dois (`Kp = 184`, `Ki = 8464`), então os dois têm o mesmo
  polinômio característico: `s² + 184·s + 8464`.

### Polos

- `Δ = 184² − 4·8464 = 0`, então há uma raiz real dupla: `s = −Kp/2 = −92 rad/s`.
  Os ganhos foram escolhidos para isso: `184 = 2·92` e `8464 = 92²`.
- Constante de tempo: `1/92 ≈ 10,87 ms`.

| Δ | Raízes | Resposta |
|---|---|---|
| > 0 | duas reais distintas | superamortecido: não oscila, mas é lento |
| = 0 | uma real dupla | **criticamente amortecido**: o mais rápido sem oscilar |
| < 0 | par complexo | subamortecido: oscila |

### Zero, e por que existe sobressinal

- O PI é `Kp + Ki/s = (Kp·s + Ki)/s`. O **zero** está onde o numerador zera:
  `s = −Ki/Kp = −46`.
- O zero está na **metade** da distância do polo (−92) até a origem, ou seja, é **mais lento**
  que os polos. Isso gera sobressinal mesmo com polos críticos.
- Resposta a um degrau em `u_r`: `u(t) = 1 − e^{−92t}·(1 − 92t)`.
  - Pico de **≈ 13,5 %** (`e⁻²`) em `t = 2/92 ≈ 22 ms`.
  - Assenta (±2 %) em **≈ 60 ms**.
- Intuição: o termo proporcional dá um "chute" `Kp·e` imediato no degrau, e o integrador
  continua empurrando depois que o erro zera.

### Integral em tempo discreto

- Usa-se a regra do retângulo (Euler). A cada ativação, `soma ← soma + e·T`, com
  `T = 0,002 s` nas tarefas (d) e (e).
- Não se guardam os elementos, só a **soma acumulada**.
- A variável é **declarada antes do laço** e **atualizada dentro** dele. Se fosse declarada no
  corpo do `while`, seria reiniciada a cada iteração.
- Ela é privada da tarefa: só (d) ou (e) usa, então não precisa de semáforo.

## 3. Dinâmica, tarefa (a)

- É o mesmo método do `next_x` do lab 7 (Euler): `u ← u + dt·u̇`, com
  `u̇ = f(u) + F·τ` e `dt = 0,001 s`.
- Um laço sobre as 2 componentes de `u`.

## 4. Referência

- `x_r = (5/π)·cos(0,2π·t)`. O π é uma **constante**; a função continua sendo de `t`.
- Há dois "períodos" diferentes:
  - **Tarefa (i): 50 ms**, que é de quanto em quanto tempo a referência é recalculada.
  - **Movimento: `T = 2π / 0,2π = 10 s`**, que é o tempo de uma volta no círculo.
- Velocidade na trajetória: `v = 2πR/T = 2π·(5/π)/10 = 1 m/s`.
- O raio `5/π` foi escolhido para que **uma volta dure 10 s** (o sentido inverte em t = 10 s,
  e o robô volta pelo **mesmo círculo no sentido contrário**, não é um 8 — corrigido em
  06/12, ver `prj-tickets.md`) e para que **v = 1 m/s**: `R = v·T/(2π) = 5/π ≈ 1,59 m`.
- Com o robô sobre a trajetória, espera-se `u_r1 ≈ 1 m/s`. Serve para conferir o resultado.
- `x(0) = [0 1 0]ᵀ`, mas a referência começa em `(5/π, 0) ≈ (1,59; 0)`. O robô **começa fora da
  trajetória**, e o controle de pose precisa levá-lo até ela.

## 5. Volume de dados e log

| Tarefas | Período | Ativações em 20 s |
|---|---|---|
| (a), (c) | 1 ms | 20 000 cada |
| (d), (e) | 2 ms | 10 000 cada |
| (b), (f), (g), (h) | 10 ms | 2 000 cada |
| (i) | 50 ms | 400 |
| **Total** | | **68 400** |

A fila do lab 7 tem 1170 posições. A 1000 registros/s, ela enche em ~1,17 s se o logger não
esvaziar.

### Dois tipos de dado

| Tipo | Exemplo | Caminho |
|---|---|---|
| **Sinais do sistema** | `y(k)` (2000 em 20 s), `x_r`, `y_r`, `θ_r` (400 em 20 s) | fila → logger, como no lab 7 |
| **Medições da própria tarefa** | tempo de computação, jitter | só a própria tarefa consegue medir → guarda em memória, entrega no fim |

- O **controle não depende do log**. Perder registros afeta só o relatório.
- Mandar as medições pela fila (até 1000/s) faria a fila encher com hackbench. As perdas
  cairiam justamente na medição com carga, que é a que o item 5 quer comparar.

### Decisão: estratégia A

- Cada tarefa grava as suas medições num **vetor pré-alocado**. O logger grava tudo em disco
  **depois** que as RT terminam.
- Ocupa `68 400 × 16 B ≈ 1,1 MB`, o que não é problema.
- Permite histograma e gráfico de jitter no tempo. A estratégia B (`n`, `Σx`, `Σx²`, mín, máx)
  só daria a tabela.
- Os vetores são alocados **antes do laço RT**, e antes de as threads rodarem, com
  `mlockall(MCL_CURRENT | MCL_FUTURE)`.
  - O motivo é **falta de página**, não cache. Sem o lock, a página física só é criada na
    primeira escrita: há um page fault, o kernel aloca e zera (microssegundos). Pior, uma
    página pode ir para o swap (milissegundos, vindo do disco).
- Tamanho de cada vetor: `20 s / T` **com margem**, e com **checagem do índice** antes de
  escrever. O número exato de iterações depende da condição do laço e da liberação, e escrever
  além do fim corrompe a memória.

### Medições

| Medida | Relógio | O que é |
|---|---|---|
| **Jitter / latência** | `CLOCK_MONOTONIC` | `L(k) = início real − (t0 + k·T)`, como no lab 7 |
| **Tempo de computação** | `CLOCK_THREAD_CPUTIME_ID` | só o tempo em que a thread ocupou a CPU |
| **Tempo de resposta** | `CLOCK_MONOTONIC` | `fim − início` (inclui as preempções) |

- O tempo de computação é a base do **WCET** usado na análise de tempo de resposta (item 7).
  Medir com `CLOCK_MONOTONIC` inflaria a análise.
- Na (a), de maior prioridade, os dois relógios dão quase o mesmo valor. Ela só é interrompida
  por IRQs e por threads do kernel de prioridade 99 (`migration`, `watchdog`).
- Na (i), de menor prioridade, a diferença é grande, **se** as tarefas estiverem no mesmo
  núcleo.
- **Vários núcleos:** o SCHED_FIFO ordena as tarefas **por núcleo**. Em outro núcleo, a (i) roda
  em paralelo e pode nem ser preemptada. Por isso há os testes com `taskset` (tudo num núcleo ×
  livre), e vale comentar isso no relatório.

## 6. Prioridades (Rate Monotonic + precedência)

- O RM ordena por período: 1 ms > 2 ms > 10 ms > 50 ms.
- **O RM não decide empates.** O critério de desempate é o **fluxo de dados (precedência)**:

  ```
  (d),(e) --v--> (c) --τ--> (a) --u--> (c),(d),(e)
  ```

  - **(a) acima de (c).** A ordem de um controle real é medir → calcular → atuar. A planta (a)
    produz o `u` "medido", e logo depois a (c) calcula `τ` com o `u` fresco.
  - **(d) × (e).** Uma não usa dado da outra, então a ordem entre elas é indiferente.
- A (c) roda antes de (d) e (e). Por isso ela usa o `v` do período anterior de 2 ms; esse
  atraso é inerente ao desenho.

## 7. Concorrência

- O professor proibiu o `trywait`: só `sem_wait`.
- **Inversão de prioridade:** uma tarefa de baixa prioridade pega o semáforo, é preemptada por
  uma de prioridade média, e a de alta prioridade fica esperando.
- O semáforo POSIX não tem herança de prioridade. Solução: **protocolo de teto (ceiling)**.
  - Com o próprio pthread, é um mutex com `PTHREAD_PRIO_PROTECT`.
  - Se ele não puder, emular o ICPP: a tarefa sobe para a prioridade-teto antes de entrar na
    seção crítica e desce ao sair.
- **Resolvido (07/12):** o professor só proibiu o `trywait`. Foi implementado o ICPP
  emulado sobre os semáforos (`cs_enter`/`cs_exit`). O `PTHREAD_PRIO_PROTECT` foi
  descartado: numa thread `SCHED_OTHER` (o logger) o lock devolve `EINVAL`. Ver
  `prj-tickets.md`, PRJ-08.
- **Uma seção crítica não impede preempção.** O semáforo só impede que *outra tarefa entre na
  mesma seção*.

## 8. Bug herdado do lab 7: `lib_calculus/derivate.c`

A tarefa (b) vai reaproveitar este arquivo. Pela eq. (1):
`ẋ_c = cos(θ)·u₁`, `ẏ_c = sen(θ)·u₁` e `θ̇ = u₂`.

- O código troca `sen` e `cos` entre `ẋ_c` e `ẏ_c`.
- O código não multiplica pelo `u₁`. No lab 7 isso não aparecia, porque lá `u₁ = 1` sempre.
- Nomes e comentários ainda estão em português (`seno_matriz`, "calula seno e cos").

## 9. Próximo passo: PRJ-01 (malha interna)

- **Escopo:** (a) dinâmica, (c) linearização, (d) PI linear e (e) PI angular, como threads RT,
  com `u_r` constante.
- **Aceite:** com degrau `u_r1 = 1 m/s` e `u_r2 = 0`, o `u₁` atinge um pico de ≈ 1,135 em
  ~22 ms e assenta em 1 por volta de 60 ms. O `u₂` fica em 0.
- **Antes de codar:** montar a tabela de variáveis compartilhadas (variável | quem escreve |
  quem lê | proteção).
- **Branch:** `git switch -c project`.
