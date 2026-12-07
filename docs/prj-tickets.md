# Projeto final: o que foi feito em cada ticket

Escrito em 06/12/2026. A partir do PRJ-01b, o código foi escrito pelo Claude a pedido do
Felipe, no estilo dos labs. Este documento explica **o que** mudou, **por que** e **como
conferir**, para que ele possa defender cada linha na apresentação.

Documentos relacionados: o enunciado está em [`prj.pdf`](prj.pdf), os conceitos em
[`prj-concepts.md`](prj-concepts.md) e o estado do projeto em
[`prj-session-notes.md`](prj-session-notes.md).

---

## Como rodar (resumo)

```
make                          # na raiz: libs primeiro, main por último
cd lab
./run_experiments.sh          # sem carga + com hackbench, todos os cores
./run_experiments.sh 0        # o mesmo, preso no core 0 (é o caso que valida a RTA)
```

Uma execução avulsa é `sudo ./main teste`. Ela grava `teste_*.dat` e imprime o display a
cada 200 ms. No fim, mostra uma tabela com o número de ativações, os deadlines perdidos e
os máximos de latência, computação e resposta de cada tarefa.

---

## Visão geral da arquitetura

### Tarefas

| Letra | Arquivo | Período | Prio | Lê | Escreve |
|---|---|---|---|---|---|
| (a) dinâmica | `new_gen_u.c` | 1 ms | 90 | τ | u |
| (c) linearização | `gen_torque.c` | 1 ms | 85 | u, v₁, v₂ | τ |
| (d) PI linear | `gen_v_cmd_1.c` | 2 ms | 80 | u₁, u_r1 | v₁ |
| (e) PI angular | `gen_v_cmd_2.c` | 2 ms | 80 | u₂, u_r2 | v₂ |
| (b) cinemática | `kinematics.c` | 10 ms | 75 | u | x, e a fila de log (y, u) |
| (f) transformação | `gen_x_bar.c` | 10 ms | 70 | x, x_r | x̄ |
| (g) polar | `gen_polar.c` | 10 ms | 65 | x̄ | e, ψ, α |
| (h) controle de pose | `gen_u_r.c` | 10 ms | 60 | e, ψ, α | u_r |
| (i) referência | `gen_x_r.c` | 50 ms | 55 | t | x_r, e a fila de log (x_r) |
| (j) logger | `logger.c` | — | OTHER | fila | arquivos e cópia para o display |
| (j) display | `display.c` | 200 ms | OTHER | cópia do logger | tela |

**Prioridades:** seguem o Rate Monotonic (1 ms > 2 ms > 10 ms > 50 ms). Os empates são
decididos pelo **fluxo de dados**: (a) antes de (c), porque mede antes de calcular; e
(b) → (f) → (g) → (h), para que, num core só, cada tarefa de 10 ms já leia o valor que a
anterior acabou de produzir **no mesmo período**. (d) e (e) têm a mesma prioridade, porque
uma não usa dado da outra.

### Fluxo de dados

```
           (i) x_r ──────────────┐
                                 v
(a) u ──> (b) x ──────────────> (f) x̄ ──> (g) e,ψ,α ──> (h) u_r ──> (d),(e) v ──> (c) τ ──> (a)
  └──────> (c), (d), (e)
(b) y,u ──┐
(i) x_r ──┴──> fila ──> logger ──> arquivos
                          └──> cs_display ──> display (tela)
```

### Seções críticas: uma struct por variável compartilhada

Ficam todas em `include/rt_tasks.h` e são instâncias únicas no `main`. As structs de
tarefa guardam **ponteiros** para elas, exatamente o desenho que tu fez no PRJ-01.

| Struct | Quem escreve | Quem lê |
|---|---|---|
| `critical_u` | (a) | (b), (c), (d), (e) |
| `critical_torque` | (c) | (a) |
| `critical_v_cmd_1` / `_2` | (d) / (e) | (c) |
| `critical_u_r` | (h) | (d), (e) |
| `critical_x` | (b) | (f) |
| `critical_x_r` | (i) | (f) |
| `critical_x_bar` | (f) | (g) |
| `critical_polar` | (g) | (h) |
| `critical_buffer` (fila) | (b), (i) | logger |
| `critical_display` | logger | display |
| `critical_end` | todas as RT (contador) | main (conferência no fim) |

Só se usa `sem_wait` (o `trywait` foi proibido pelo professor). Cada tarefa pega **um
semáforo por vez**, nunca dois aninhados, então não há deadlock possível.

---

## PRJ-01b: fechar a malha interna

### 1. Erro de compilação na (e)
O bloco da espera inicial foi colado da (d) com `next_activation_v_cmd_1` e `res_v_cmd_1`.
O `make` no `lab/` passou só porque ligou com o `librealtime.a` antigo (ver item 6).

Desta vez a (e) foi **gerada** a partir da (d) com `sed`, trocando nomes e índices, e
conferida com `diff` e `grep`. O que sobra de diferença entre as duas é exatamente o índice
`[0]` → `[1]` e os nomes.

### 2. Liberação síncrona (a causa do pico de 1,42)
O CSV do PC do lab mostrou 7 ativações com u = 0 e um I inicial de 0,004 a 0,006. Isso
significa que as threads nasciam **depois** de t0. Com `TIMER_ABSTIME`, um instante que já
passou faz o `clock_nanosleep` retornar na hora, e a tarefa roda várias ativações em rajada.
Na (d), cada ativação da rajada somou e·T com u = 0: é o **windup** da integral.

**Correção:**
- t0 = agora + `START_OFFSET_NS` (500 ms);
- toda tarefa dorme até t0 antes do laço (`sleep_until`);
- o `main` avisa no stderr se terminou de criar as threads depois de t0;
- a pilha das threads foi reduzida para 256 KiB (`pthread_attr_setstacksize`). Com
  `mlockall(MCL_FUTURE)`, os 8 MiB padrão eram travados na RAM a cada `pthread_create`,
  e era isso que tornava a criação lenta.

### 3. Funções auxiliares em `lib_rt_tasks/rt_utils.c`
O laço de retry do `sem_wait` e o do `clock_nanosleep` se repetiam dezenas de vezes. Viraram
funções, como tu já tinha feito com o `timespec_add_ns` no lab 7. **O código dentro delas é
o mesmo laço dos labs:**
- `sem_wait_retry(sem)` faz `sem_wait` com retry em `EINTR` e retorna -1 em caso de erro,
  com o `errno` preenchido. O `perror` continua na tarefa, que sabe qual semáforo falhou;
- `sleep_until(&t)` faz `clock_nanosleep` absoluto com retry em `EINTR` e retorna o código
  de erro;
- `finish_task(cs_end)` incrementa o contador de tarefas que terminaram.

### 4. Medição de tempo (estratégia A) em `lib_rt_tasks/timing.c`
- `timing_init` reserva **antes das threads** um vetor com uma posição por ativação, mais
  uma margem, e dá `memset` nele. Com o `mlockall`, as páginas já estão na RAM, então o laço
  RT nunca sofre page fault ao escrever ali.
- Em cada ativação:
  - `timing_start` lê o `CLOCK_MONOTONIC` e o `CLOCK_THREAD_CPUTIME_ID` no início;
  - `timing_stop` lê os dois no fim e grava:
    - **latência** = início − (t0 + k·T), que é o jitter de ativação;
    - **computação** = tempo de CPU da thread, a base do WCET da RTA;
    - **resposta** = fim − (t0 + k·T). Se passar do período, é um deadline perdido.
- `timing_stop` nunca escreve além do fim do vetor.
- O `main` grava `<prefixo>_timing_<tarefa>.dat` **depois** do join, então não há nenhuma
  escrita em disco durante o laço RT.

### 5. Laço padronizado
Todas as tarefas RT seguem o mesmo esqueleto:
1. espera em t0;
2. `while (next_activation_ns - time_init < DURATION_NS)`, com `next_activation_ns`
   começando em `time_init`. Assim cada tarefa faz exatamente 20 s / T ativações (a tabela
   do `main` mostra 20000, 10000, 2000 e 400);
3. `timing_start`;
4. ler → calcular → escrever, com as contas **fora** das seções críticas;
5. `timing_stop`;
6. somar o período a partir de t0, nunca a partir de "agora", para não acumular drift;
7. `sleep_until`.

### 6. Build: `Makefile` na raiz e dependências
- O `make` na raiz entra em `lib_calculus`, `lib_buffer`, `lib_rt_tasks` e `lab`, **nessa
  ordem**.
- O `lab/Makefile` agora tem as `.a` como dependência do `main`. Se uma lib muda, o `main`
  é religado (era a causa do teste com binário velho).
- As libs agora fazem `-include` dos `.d`. Mudar um header recompila quem o inclui.

### Validação
O teste do degrau (u_r = [1, 0]) foi feito antes da integração. A malha interna agora é
validada dentro do sistema completo: u segue u_r (colunas 5 e 6 do `_y.dat`).

---

## PRJ-02: cinemática (b)

- **`derivate.c` corrigido** conforme a eq. (1): ẋ_c = cos θ·u₁, ẏ_c = sen θ·u₁ e θ̇ = u₂.
  Antes, o seno e o cosseno estavam trocados e faltava o ×u₁. Os nomes passaram para o
  inglês.
- **`result_y.c` removido.** Pela eq. (3), y = I·x, ou seja, y = x. O deslocamento `D` era
  do modelo do lab 7.
- A (b) publica **x(k)** e só depois integra para x(k+1), com Euler e dt = 10 ms (o mesmo
  `next_x` do lab 7). Assim, o primeiro registro do log é exatamente x(0) = [0 1 0].
- A cada ativação, a (b) põe y e u na fila do logger. O u no log permite ver a malha
  interna funcionando.

---

## PRJ-03: referência (i) e malha externa (f)(g)(h)

### Equações
- **(i):** x_r = (5/π)·cos(0,2π t). O y_r e o θ_r trocam de sinal em t = 10 s. O t é o
  instante **nominal** k·50 ms, e não o relógio lido, para que a referência não dependa do
  jitter.
- **(f):** x̄ = R(θ_r)(x − x_r), eq. (8).
- **(g):** e = √(x̄² + ȳ²), ψ = atan2(ȳ, x̄) e α = θ̄ − ψ, eq. (9) a (11).
- **(h):** u_r1 = −γ₁ e cos α e u_r2 = −γ₂ α − γ₁ cos α sen α + γ₁ (λ₃/λ₂) cos α (sen α / α) ψ,
  eq. (12) e (13).
  - **sen α / α** vale 1 quando α → 0 (limite). O código usa 1 quando |α| < 10⁻⁶, para
    não dividir por zero.

### Decisão 1: normalizar os ângulos (`wrap_angle`)
Em t = 10 s, o θ_r salta de **+2π para −2π**. É o mesmo ângulo, mas o controle vê um erro
de 4π. Simulei as equações do enunciado em Python, com os mesmos períodos:

| | Erro de posição máximo depois de 5 s |
|---|---|
| α sem normalizar | **1,63 m** (o robô se perde por ~5 s) |
| θ̄ e α normalizados em (−π, π] | **0,17 m** |

Por isso o θ̄ (na f) e o α (na g) passam por `wrap_angle`, que usa
`atan2(sen, cos)`. Vale citar no relatório: é uma decisão de projeto que não está no
enunciado.

### Decisão 2: e, ψ e α numa struct só (`critical_polar`)
Os três são produzidos juntos e consumidos juntos. Com três semáforos, a (h) poderia ler o
e de uma ativação da (g) e o α da seguinte. A versão anterior do header tinha `cs_e`,
`cs_fi` e `cs_alpha` separados.

### Decisão 3: valores iniciais no `main`
- `cs_x` começa em x(0) e `cs_x_r` em x_r(0) = (5/π, 0, 0).
- Num core só, a (f) roda antes da (i), que tem prioridade menor. Então, na primeira
  ativação, ela lê o valor inicial, e esse valor já precisa ser válido.

### Observações para o relatório
- **A referência não é um "8".** Depois de 10 s, o robô percorre o **mesmo círculo no
  sentido contrário**. Isso corrige o `prj-concepts.md`.
- **O θ do robô não converge para o θ_r.** O θ_r = 0,2πt é o ângulo **polar** do ponto no
  círculo, não a direção da tangente, que seria θ_r ± π/2. A posição segue a referência,
  mas o θ̄ não vai a zero.
- Até t = 10 s, o robô anda **de ré** (u₁ < 0). Depois da troca, anda de frente.
- A referência muda em degraus a cada 50 ms, e o controle de pose roda a 10 ms. Por isso o
  u_r tem um "dente de serra" de 50 ms. A velocidade média é ≈ 1 m/s, como esperado.
- **A troca em t = 10 s é a manobra mais sensível.** Nos testes sem RT (SCHED_OTHER, ordem
  das threads aleatória), 2 de 3 execuções fizeram uma volta extra antes de recuperar. Com
  `taskset -c 0` e na simulação (ordem fixa), o erro máximo depois de 5 s ficou em
  0,18 m.
- **Confirmado no PC do lab (06/12):** com SCHED_FIFO em **todos os cores**, não houve
  nenhum deadline perdido, mas o erro foi de 1,71 m (máximo) e 0,58 m (médio). **A causa é
  o paralelismo.** As tarefas de 10 ms acordam todas em t0 + k·10 ms. Num core só, a
  prioridade as executa em ordem, (b) → (f) → (g) → (h), e cada uma lê o valor que a
  anterior **acabou** de escrever. Em cores diferentes, elas rodam ao mesmo tempo, e cada
  uma lê o valor do período **anterior**. Isso soma ~20 ms de atraso entre medir x e
  calcular u_r.
  - Na simulação com esse atraso ("pipeline"), o erro máximo é **1,74 m**, igual ao
    medido. Sem ele, é 0,17 m.
  - Conclusão para o relatório: **a prioridade só garante a precedência num core.** Em
    multicore, o SCHED_FIFO ordena por core, e a ordem implícita do fluxo de dados se
    perde. Por isso o caso de 1 core (`taskset -c 0`) é o que vale para o gráfico do item
    4 e para a RTA.

---

## PRJ-04: log e display (j)

### Fila
- A (b) e a (i) colocam registros na fila com `sem_wait(can_send)` → `sem_wait(sem_buffer)`
  → `buffer_append` → `sem_post(sem_buffer)` → `sem_post(can_save)`. É o lab 7 sem o
  `trywait`.
- **Tamanho (o "cálculo simples" do professor):** a taxa de chegada é 100 (b) + 20 (i) =
  120 registros/s. Em 20 s, são 2400 registros. Com `BUFFER_SIZE = 2500`, cabe a execução
  inteira mesmo se o logger nunca rodar. Então o `can_send` nunca bloqueia uma tarefa RT,
  nem com 1 core e hackbench.
- As medições de tempo (68 400 registros) **não** passam pela fila: é a estratégia A.

### Logger (SCHED_OTHER)
- Tira os registros da fila e grava em `<prefixo>_y.dat` (t_us, y₁, y₂, y₃, u₁, u₂) e em
  `<prefixo>_x_r.dat` (t_us, x_r, y_r, θ_r).
- Copia o último valor para a `critical_display`.
- **Condição de fim:** o `main`, depois do join de todas as RT, faz **um `sem_post(can_save)`
  extra**. O logger acorda, encontra a fila vazia e termina. É a mesma ideia do lab 7. Ela
  funciona porque há uma ficha por item, mais uma: a fila vazia só aparece depois que o
  último item foi gravado.

### Display (SCHED_OTHER, 200 ms)
- Mostra o t, o y = (x_c, y_c, θ) e o x_r, como pede o item 3.
- Lê **só a cópia do logger**. Assim, uma tarefa não-RT nunca segura um semáforo de que
  uma tarefa RT precise.
- Termina quando o logger marca `logger_finished`.

---

## PRJ-05: medições (itens 5 e 6)

- **`lab/run_experiments.sh`** roda o `main` sem carga e com `hackbench` em laço no fundo,
  tira o `ps -axHo pid,policy,ni,pri,rtprio,pcpu,psr,cmd` aos ~5 s de cada execução e chama
  o script de análise. O argumento opcional é o core: `./run_experiments.sh 0` usa
  `taskset -c 0` para o `main` **e** para o hackbench, porque a carga tem que disputar o
  mesmo core.
- **Item 6:** no `ps`, as threads RT aparecem com policy `FF` e rtprio 55 a 90. O logger e
  o display aparecem como `TS` (SCHED_OTHER). A coluna `psr` mostra o core: com
  `taskset -c 0`, tudo fica no 0.
- **Item 5:** a tabela é impressa pelo `plot_project.py` e salva em
  `figures/timing_statistics.csv`. Para cada tarefa e cenário, ela traz média, variância,
  desvio, mínimo e máximo de:
  - **C**, o tempo de computação (CPU da thread);
  - **J**, o jitter de ativação, ou seja, o atraso do início em relação a t0 + k·T.
- **Protocolo de teto:** implementado em 07/12 (ICPP emulado sobre os semáforos), ver
  PRJ-08.

---

## PRJ-06: análise de tempo de resposta (item 7)

Está no `plot_project.py` (`response_time_analysis`). Para cada tarefa i, da maior para a
menor prioridade:

> R_i = C_i + B_i + Σ_{j ∈ hp(i)} ⌈R_i / T_j⌉ · C_j

Itera até convergir ou passar do deadline (D = T).
- **C** = WCET medido, ou seja, o **maior** tempo de computação entre os cenários (com
  carga, se houver).
- **hp(i)** = tarefas de prioridade maior **ou igual**. A (d) e a (e) interferem uma na
  outra (SCHED_FIFO com a mesma prioridade).
- **B_i (bloqueio)** é calculado de duas formas:
  - `B_icpp`: o que o código usa (PRJ-08). Uma seção crítica de uma tarefa de prioridade
    menor (ou do logger) num semáforo cujo **teto** é ≥ à prioridade de i, **mesmo que i
    não use esse semáforo**. Exemplo: a (h), prioridade 60, não divide nada com a (i), mas
    quando a (i) entra em `cs_x_r` ela sobe para 70 e a (h) espera. Como não medimos a
    seção crítica sozinha, ela é limitada pelo C inteiro da tarefa, o que é pessimista.
  - `B_plain`: para comparação, semáforo comum sem protocolo. Enquanto a tarefa baixa
    segura o semáforo, as tarefas de prioridade **intermediária** podem preemptá-la
    (inversão de prioridade), então o C delas entra no B.
  - O logger, que não é RT, divide a fila com a (b) e a (i). A seção crítica dele (um
    `buffer_take`) foi contada como 10 µs.
- **A RTA vale para 1 core.** Por isso, a execução com `taskset -c 0` é a que valida a
  análise. Com vários cores, o SCHED_FIFO ordena por core, e a análise uniprocessador é só
  uma referência pessimista.

**Resultado do meu teste:** foi sem RT, nesta máquina, então os números não valem para o
relatório. U ≈ 0,33, e todas as tarefas cumprem o deadline nas duas formas de B (a maior
resposta ficou em ~0,62 ms para T = 50 ms). Refaz com os dados do PC do lab.

---

## PRJ-07: relatório (checklist)

1. Arquitetura: a tabela de tarefas, o fluxo de dados e as seções críticas (copiar daqui).
2. Prioridades: o RM mais o desempate pelo fluxo de dados.
3. **Item 4:** `figures/trajectory.png` e `figures/y_k.png`.
4. **Item 5:** a tabela `timing_statistics.csv`, sem carga × com carga, e o
   `comp_time.png`. Comentar o aumento do máximo e do desvio com hackbench.
5. **Item 6:** o `noload_ps.txt` e o `load_ps.txt`.
6. **Item 7:** a tabela `rta.csv` e a explicação do B_icpp × B_plain.
7. Decisões: a liberação síncrona (e o bug da rajada que ela resolveu), o `wrap_angle`, a
   estratégia A de medição e o tamanho da fila.
8. Limitações: o teto emulado custa ~7 µs por ativação, a manobra em t = 10 s é sensível e o θ não
   converge para o θ_r.

---

## Perguntas prováveis na apresentação

- **Por que o t0 fica 500 ms no futuro?** Para que todas as threads já existam em t0. Sem
  isso, a que nasce tarde roda várias ativações em rajada, e a integral do PI dispara (foi
  o pico de 1,42).
- **Por que a F⁻¹ é calculada fora do laço?** F é constante. Dentro do laço, ela só
  aumentaria o C da (c), e o C entra na RTA de todas as tarefas de prioridade menor.
- **Por que a (a) não relê o u?** O u é o **estado** da própria (a). Ninguém mais o
  escreve, então ela o guarda numa variável local e só publica.
- **Em regime permanente, quanto valem e, v e I?** e = 0. Como u̇ = v e u está parado,
  v = 0. Então Kp·0 + Ki·I = 0, e I = 0.
- **Por que `CLOCK_THREAD_CPUTIME_ID` para o tempo de computação?** Ele conta só o tempo
  em que a thread ocupou a CPU. O `CLOCK_MONOTONIC` incluiria as preempções e inflaria o
  WCET.
- **Por que somar o período a t0, e não a "agora"?** Para não acumular drift: cada
  ativação tem o alvo exato t0 + k·T.
- **Por que a fila tem 2500 posições?** São 120 registros/s × 20 s = 2400. Cabe tudo,
  então a tarefa RT nunca espera o logger por falta de espaço.
- **Pode haver deadlock?** Não. Nenhuma tarefa segura dois semáforos ao mesmo tempo.
- **Onde há inversão de prioridade?** Em qualquer semáforo dividido entre prioridades
  diferentes. Por exemplo, a (h) segura o `cs_u_r` e a (d) espera; enquanto isso, a (b), a
  (f) e a (g) poderiam preemptar a (h). É o `B_plain` da RTA. Com o ICPP, a (h) sobe
  para 80 dentro do `cs_u_r`, e o bloqueio da (d) fica limitado a uma seção crítica.
- **Por que emular o ICPP, e não usar `PTHREAD_PRIO_PROTECT`?** O logger tem de ser
  `SCHED_OTHER` (enunciado), e nele o lock do mutex com teto devolve `EINVAL` (testado).
- **Quanto custa o teto?** Duas chamadas de sistema por seção crítica (subir e descer),
  ~7 µs por ativação de (c). A (a) não paga: a prioridade dela (90) já é o teto.
- **Com um núcleo e ICPP, o `sem_wait` bloqueia?** Não: quem está no teto não é
  preemptado por outro usuário do mesmo semáforo, então ele sempre está livre. Com
  vários núcleos pode bloquear, e é o semáforo que garante a exclusão mútua.
- **Por que C e J ficam menores com carga?** Sem carga o núcleo fica ocioso: baixa a
  frequência (`powersave`) e entra em C-states profundos (até 680 µs para acordar). O
  hackbench o mantém ocupado no clock máximo.

---

## PRJ-08: protocolo de teto (ICPP), 07/12

- **Exclusão mútua:** continua com os semáforos binários e `sem_wait` (o `trywait` é
  proibido). `can_send`/`can_save` são sincronização (vagas e itens da fila), não exclusão
  mútua, e ficam sem teto. `sem_display` só é usado por logger e display (não-RT).
- **Teto de cada semáforo** = maior prioridade entre os usuários (`CEIL_*` em
  `rt_tasks.h`):

  | Semáforo | Usuários | Teto |
  |---|---|---|
  | `cs_u` | (a), (b), (c), (d), (e) | 90 |
  | `cs_torque` | (a), (c) | 90 |
  | `cs_v_cmd_1` / `cs_v_cmd_2` | (c), (d) / (c), (e) | 85 |
  | `cs_u_r` | (d), (e), (h) | 80 |
  | `cs_x` | (b), (f) | 75 |
  | `sem_buffer` | (b), (i), logger | 75 |
  | `cs_x_r` | (f), (i) | 70 |
  | `cs_x_bar` | (f), (g) | 70 |
  | `cs_polar` | (g), (h) | 65 |
  | `sem_end` | todas as RT, uma vez no fim | 90 |

- **`cs_enter(sem, ceiling, &old)`:** guarda política e prioridade, sobe para
  `SCHED_FIFO`/teto (se a thread estiver abaixo) e **depois** faz `sem_wait`.
  **`cs_exit(sem, &old)`:** `sem_post` e **depois** restaura. Ao baixar a prioridade, o
  Linux põe a thread na frente da fila da nova prioridade (`sched(7)`).
- **Logger:** é `SCHED_OTHER`, mas dentro de `sem_buffer` vira `SCHED_FIFO 75`. Assim o
  hackbench não o preempta enquanto (b) ou (i) esperam a fila.
- **Custo (medido, núcleo 0, sem carga):** C médio de (c) 0,97 → 8,28 µs; (h) 1,14 →
  8,39 µs; (a) inalterada. U passa a 0,062 em um núcleo.
- **Validação:** erro após 5 s idêntico (0,173/0,122 m); 0 deadlines perdidos com e sem
  carga, em 1 e em todos os núcleos (`lab/results/`).
