# Projeto final — notas de sessão (tutor)

Última atualização: 2026-12-07. Ler **antes** de qualquer coisa ao retomar.
O jeito de trabalhar (senior/junior por tickets, estilo de review, regras)
continua o de `docs/lab5-session-notes.md`, seção "Como trabalhamos".
Estado final do lab 7 (base do projeto): `docs/lab7-session-notes.md`.

## Enunciado (`docs/prj.pdf`) — entrega **10/12/2026** (Moodle) + apresentação

Robô diferencial com controle em cascata. Tarefas e períodos:

| Tarefa | Período | Entra | Sai | Tipo |
|---|---|---|---|---|
| (a) dinâmica (u̇ = f(u) + Fτ) | 1 ms | τ | u | planta |
| (c) linearização τ = F⁻¹(v − f(u)) | 1 ms | v, u | τ | controle |
| (d) PI de v (Kp 184, Ki 8464) | 2 ms | ur1, u1 | v1 | controle |
| (e) PI de ω | 2 ms | ur2, u2 | v2 | controle |
| (b) cinemática (ẋ = B(x3) u) | 10 ms | u | x, y | planta |
| (f) transformação (8) | 10 ms | x, xr | x̄ | controle |
| (g) polar (9–11) | 10 ms | x̄ | e, ψ, α | controle |
| (h) pose (12–13), γ1 10, γ2 1, λ2 0,1, λ3 0,1 | 10 ms | e, ψ, α | ur1, ur2 | controle |
| (i) referência (xr, yr, θr; troca em 10 s) | 50 ms | t | xr | controle |
| (j) interface + disco | — | tudo | tela, arquivos | não-RT |

x(0) = [0 1 0]ᵀ. Entregáveis: gráfico de y(k) com xr, yr (20 s); tabela de
**tempo de computação** e seu jitter (média, var, std, mín, máx) sem/com
`hackbench`, por tarefa; `ps -axHo pid,policy,ni,pri,rtprio,pcpu,psr,cmd`;
**análise de escalonabilidade por tempo de resposta** (RTA, usa WCET medido);
fontes soltos + relatório PDF.

## Base

Branch `lab7-threads` (`16d4d4a`): threads, memória compartilhada +
semáforos, logger com fila + display periódico não-RT, `clock_nanosleep`
absoluto, `mlockall`, `create_threads` com `EXPLICIT_SCHED`. Pendências
herdadas do lab 7: liberação síncrona (t0 no futuro) não feita; medição com
`hackbench` não feita; colisão entre RT no `sem_buffer` gera descartes.

## Pontos de desenho a levantar (como perguntas, não dar resposta)

- Escala 1 ms: inversão de prioridade de 100 µs = 10 % do período →
  `sem_wait` × `trywait` × mutex com `PTHREAD_PRIO_INHERIT`.
- Volume de log: tarefas de 1 ms × 20 s = 20 000 ativações cada (~68 000
  registros de timing no total) → fila atual (1170) não comporta; alternativa:
  timing em arrays locais pré-alocados (já travados pelo `mlockall`) e gravação
  depois do laço.
- Tempo de computação = fim − início da ativação (duas leituras de relógio:
  certo para **medir**, errado para **controlar** o período).
- Prioridades por Rate Monotonic: 1 ms > 2 ms > 10 ms > 50 ms; desempate entre
  tarefas de mesmo período pelo fluxo de dados.
- Integração: dinâmica com passo = 1 ms, cinemática com passo = 10 ms
  (`DT` tem que bater com o período de cada uma).

## Decisões do aluno (23/11)

- **Só `sem_wait`** (recomendação do professor). Monitor (dado + funções que
  fazem wait/post) = melhoria se sobrar tempo. Lembrar: `sem_wait` entre
  prioridades diferentes → termo de **bloqueio B_i** na RTA (item 7).
- Ritmo **acelerado**; disponibilidade ainda indefinida.
- Git **mínimo** também no projeto (aprende git num projeto futuro): eu dou os
  comandos exatos, commit direto na branch.
- Branch **`project`** a partir de `lab7-threads`.
- Professor: **`trywait` proibido** (perdia dados). Mutex não foi proibido →
  perguntar a ele se aceita `pthread_mutex` com `PTHREAD_PRIO_PROTECT`/`INHERIT`;
  se não, emular ICPP (subir prioridade ao teto em volta do `sem_wait` com
  `pthread_setschedprio`). Decidir no PRJ-05, quando o mapa tarefa × recurso
  estiver pronto (define os tetos). RTA com teto: B_i = maior seção crítica
  de tarefa mais baixa em recurso com teto ≥ P_i.
- **Protocolo escolhido: ceiling (teto)**, preferido à herança (23/11). Ainda
  falta confirmar com o professor se mutex `PTHREAD_PRIO_PROTECT` é aceito;
  senão, emular ICPP com semáforo. Entra no PRJ-05.
- Cores: aluno quer "rodar e ver" com 1, 2, N cores → `taskset -c ...` sem
  mudar código. Execução com **1 core** é a que valida a RTA (uniprocessador);
  multi-core vira discussão. Prever: com 1 core, logger/display não-RT podem
  ficar sem CPU → fila enche.
- Fila do logger: professor mencionou "cálculo simples" → taxa de chegada ×
  tempo máximo sem o logger esvaziar. Deixar ele calcular (Σ 1/T_i).

## Roteiro (proposto)

| Ticket | O quê | Validação |
|---|---|---|
| **PRJ-01** | malha interna: (a) dinâmica, (c) linearização, (d)(e) PI, ur constante | u → ur: polos duplos em −92 rad/s, MAS o zero do PI em −46 dá sobressinal ≈ 13,5 % (e⁻²) em t ≈ 22 ms; assenta (2 %) ~60 ms |
| PRJ-02 | (b) cinemática | robô anda com u da malha interna |
| PRJ-03 | (i) referência + (f)(g)(h) → malha fechada | y segue xr (círculos de raio 5/π ≈ 1,59 m) |
| PRJ-04 | log/display: y(k), xr, yr + tempo de computação (arrays locais?) | gráfico item 4 |
| PRJ-05 | liberação síncrona, RM, `mlockall`, medições sem/com `hackbench`, `ps` | itens 5 e 6 |
| PRJ-06 | RTA (com termo de bloqueio) | item 7 |
| PRJ-07 | relatório | — |

## Estado

- 07/12: **protocolo de teto (ICPP) implementado**, a pedido do aluno. O professor só
  proibiu o `trywait`; a exclusão mútua continua com `sem_wait`.
  - **Como:** `cs_enter`/`cs_exit` em `rt_utils.c` sobem a thread para `SCHED_FIFO` no
    teto antes do `sem_wait` e restauram o escalonamento depois do `sem_post`. Os tetos
    (`CEIL_*`) estão em `rt_tasks.h`. Detalhes e justificativas: `prj-tickets.md`, PRJ-08.
  - **Por que não `PTHREAD_PRIO_PROTECT`:** testado; numa thread `SCHED_OTHER` o
    `pthread_mutex_lock` devolve `EINVAL`, e o logger tem de ser tarefa normal (enunciado).
  - **Custo medido** (núcleo 0, sem carga, mesma máquina): C médio de (c) de 0,97 para
    8,28 µs (chamadas `sched_setscheduler`). Erro de trajetória idêntico (0,173/0,122 m).
  - **RTA:** `B_single` virou `B_icpp` (bloqueio por teto ≥ prioridade, mesmo sem
    compartilhar o semáforo). Tudo escalonável: U = 0,062, maior R = 220 µs (1 núcleo).
  - **Medições novas** em `lab/results/one_core` e `lab/results/all_cores` (0 deadlines
    perdidos). Com carga, C e J ficam **menores**: governador `powersave` e C-states (C6
    220 µs, C8 280 µs, C10 680 µs). Hipótese para os picos antigos de ~575 µs; o aluno
    decidiu **não** mexer no `main` (`/dev/cpu_dma_latency`). Teste sugerido: cyclictest
    com e sem `--laptop`.
  - **Relatório atualizado** (`docs/report/relatorio.pdf`, 14 páginas com os anexos): seção
    3.4 (ICPP), decisão 7, tabelas de `results/one_core`, RTA com `B_icpp`, 5.5 com o
    cyclictest (C-states bloqueados: média 1 µs, máx. 37 µs; `--laptop`: média 7 µs, máx.
    42 µs → os C-states explicam a média, não picos; os ~570 µs de 06/12 não se repetiram),
    5.6 com a Figura 6 (todos os núcleos) e Anexo B (scripts). `plot_jitter` entrou no
    `plot_project.py`. Capa preenchida.
  - **Falta:** entregar no Moodle até 10/12 e preparar a apresentação (ver "perguntas
    prováveis" no `prj-tickets.md`). Avisado: o aluno decide se declara o uso de IA.

- 06/12: **relatório:** o esboço e o handoff estão em `docs/prj-report-outline.md`. Um
  Claude no PC do lab termina o relatório a partir dele, sem mexer no código.

- 06/12 (noite): **projeto validado no PC do lab.** Com `taskset -c 0`, o erro de posição
  depois de 5 s é 0,173 m (máx) e 0,122 m (médio), igual à simulação. Zero deadlines
  perdidos sem e com hackbench. C máx ≤ 5 µs, U = 0,008, e a RTA dá ok em todas as tarefas.
  Com todos os cores, também 0 deadlines perdidos, mas o erro foi de 1,71 m (atraso de
  pipeline, ver prj-tickets PRJ-03). Ponto aberto: um pico de latência de ~570 µs nas
  tarefas de 1 ms (J médio de 4 µs), a investigar (kernel PREEMPT_RT? primeira ativação?).
  Falta: commit, relatório, apresentação.

- 06/12 (tarde): **exceção ao combinado**. O aluno pediu e confirmou que o Claude
  escrevesse o resto do projeto (PRJ-01b a PRJ-06) no estilo dele, documentando cada
  ticket. **Tudo está em `docs/prj-tickets.md`.** Código completo: 9 tarefas RT + logger e
  display, `rt_utils.c`/`timing.c`, `wrap_angle`, `derivate.c` corrigido, `result_y.c` e as
  tarefas do lab 7 removidos, `Makefile` na raiz, `lab/plot_project.py` (itens 4, 5 e 7),
  `lab/run_experiments.sh` (itens 5 e 6). Build limpo com `-Wextra`. Testado aqui só sem
  RT (sem root): exit 0, 0 deadlines perdidos. Com 1 core, o erro de posição depois de 5 s
  fica em ≤ 0,18 m. **Falta:** ele rodar `./run_experiments.sh` e `./run_experiments.sh 0`
  no PC do lab, conferir os gráficos (principalmente a troca em t = 10 s), commitar,
  escrever o relatório (checklist do PRJ-07) e estudar as "perguntas prováveis".

- 06/12: **PRJ-01b código completo**: `f_u.c`, (c) `gen_torque` (F⁻¹ antes do
  laço), (a) `new_gen_u` (u local, Euler `T_DYN_S`, log 200 amostras → CSV após
  o laço), `main` (4 threads, 90/80/70/70), Makefiles. Build limpo exceto
  warnings herdados `time_v_cmd_*`. Não rodei (sem root: EPERM no
  pthread_create). Simulação discreta minha (PI a 2 ms, Euler 1 ms): pico
  ≈ 1,165 em ~18 ms, assenta 2 % em ~54 ms — o atraso de amostragem aumenta o
  sobressinal vs. 13,5 % contínuo. Falta: ele rodar com sudo (u_r=[1,0] e
  [0,1]), responder a pergunta do regime permanente e as de verificação
  (por que F⁻¹ fora do laço; por que (a) não relê u do cs_u), commit.

- 05/12: **(d) e (e) aprovadas** (`gen_v_cmd_1.c`, `gen_v_cmd_2.c`): PI com
  `T_PI_S = T_PI_NS / BILLION` (0,002 s), I(k−1) (Euler p/ frente — escolha a
  registrar no prj-concepts), `fu` (= matriz F) `static const` no header.
  Erros corrigidos no caminho: corpo colado fora da função, nomes não
  renomeados, integral sem T, depois T em ns (10⁹×), (e) integrando erro da (d),
  definição global no header (multiple definition). Abertos (não bloq.):
  perror idênticos, `clock_gettime` sem uso (warning), `cs_end` mantido → main
  tem que inicializar. Pendente: pergunta do regime permanente (e=0, v_cmd=0 →
  I→0); Makefiles depois das 4 funções. Próximo: (a) ou (c).

- 02/12 (decisões da tabela): uma struct por seção crítica + uma por tarefa.
  τ: (c)→(a). u: (a)→(b,c,d,e). **v_cmd separado em dois recursos** (linear:
  (d)→(c); angular: (e)→(c)), (c) monta o vetor localmente, pegando um semáforo
  por vez (sem aninhar → sem deadlock, B menor). u_r: (h)→(d,e) (no PRJ-01 o
  `main`, constante). Valores iniciais: u = τ = v_cmd = 0, u_r = degrau do
  teste; x(0) = [0 1 0] é do robô (PRJ-02), x_r(0) = (5/π, 0, 0) — ele tinha
  confundido com [1, 0, 0].

- 02/12: aluno preparou `docs/prj-concepts.md` (01/12) — modelo, F⁻¹ (det ≈ 511,51),
  polos + zero (sobressinal 13,5 %), estratégia A de medição (vetores locais,
  `CLOCK_THREAD_CPUTIME_ID` p/ computação), prioridades (a) > (c) > (d) = (e),
  bug do `derivate.c`. **PRJ-01 detalhado e emitido** (branch `project`):
  tabela de variáveis compartilhadas antes de codar; `v_cmd` ≠ u₁; f(u)/F⁻¹ em
  `lib_calculus`; 4 `.c` novos; `main` cria só as 4 threads; validação = dinâmica
  guarda u das ~200 primeiras ativações e imprime CSV depois do laço
  (`sudo ./main velocity > velocity.csv`). Aceite: u₁ pico ≈ 1,135 em ~22 ms,
  assenta ~60 ms; u₂ ≈ 0 (e o simétrico com u_r = [0, 1]).

- 23/11: enunciado explicado; **PRJ-01 emitido**. Perguntas pendentes dele:
  (1) f(u) e F lidos da eq. (2) — conferir antes de codar (leitura do PDF:
  provavelmente f(u) = [0,00431·u2²; 0,18510·u1·u2]? **não afirmar**, deixar
  ele montar e conferir com o paper/enunciado); (2) polos da malha PI
  (s² + 184 s + 8464 = (s + 92)² → polos críticos; resposta a degrau em ur TEM sobressinal ≈ 13,5 % por causa do zero em −Ki/Kp = −46 — corrigido em 01/12);
  (3) volume de log a 1 ms.
- `docs/prj.pdf`, estas notas e o `CLAUDE.md` serão commitados por ele no
  primeiro passo do PRJ-01.
