# Esboço do relatório: instruções de handoff

> **Para o Claude que vai terminar o relatório (no PC do lab, com PREEMPT_RT):**
> - O Felipe pediu e autorizou que o relatório fosse redigido com a tua ajuda. O código do
>   projeto **está pronto e validado: não mude o código.** Se precisar de dados novos, rode
>   os scripts que já existem.
> - O relatório é em **português**, entregue em **PDF** no Moodle até **10/12/2026**,
>   junto com os fontes soltos, sem compactar. O enunciado (item 7 e "Data da entrega")
>   pede "um relatório com os gráficos gerados e uma breve análise". Mire em **8 a 12
>   páginas**.
> - **Leia antes:**
>   - [`prj.pdf`](prj.pdf): o enunciado;
>   - [`prj-tickets.md`](prj-tickets.md): a arquitetura, as decisões, as evidências e as
>     perguntas prováveis;
>   - [`prj-concepts.md`](prj-concepts.md): o modelo, os polos e zero, e a estratégia de
>     medição;
>   - [`prj-session-notes.md`](prj-session-notes.md): o estado do projeto.
> - Os trechos marcados **[PREENCHER]** dependem de arquivos que só existem no PC do lab.
>   Os números já medidos estão neste documento, na seção "Dados já medidos".

---

## 0. Antes de escrever: organizar os dados (no PC do lab)

O `run_experiments.sh` sobrescreve `noload_*`, `load_*` e `figures/`. Hoje, o `lab/` tem
os dados da execução com **1 core** (`./run_experiments.sh 0`). Separe as duas execuções:

```
cd lab
mkdir -p results/one_core results/all_cores
mv noload_* load_* figures results/one_core/
./run_experiments.sh                    # todos os cores (~1 min)
mv noload_* load_* figures results/all_cores/
sudo cyclictest -m -p 90 -i 1000 -a 0 -D 20 -q | tee results/cyclictest.txt
```

Para gerar o PDF, confira o que está instalado (`which pandoc xelatex libreoffice`). Opções:
- **Markdown + pandoc:**
  `pandoc relatorio.md -o relatorio.pdf --pdf-engine=xelatex -V geometry:margin=2.5cm -V lang=pt-BR`;
- **LaTeX direto;**
- **LibreOffice:** abrir um `.md` ou `.odt` e exportar para PDF.

Guarde a fonte do relatório em `docs/report/`. A saída final é o PDF.

---

## Estrutura proposta

### Capa
Título: "Simulação de um Robô Móvel em Tempo Real com Controle". Disciplina ENG10055,
Prof. Walter Fetter Lages, UFRGS. Aluno: Felipe. Data: dezembro de 2026.

### 1. Introdução (½ página)
- O objetivo é simular um robô diferencial com controle em cascata como tarefas de tempo
  real (pthreads `SCHED_FIFO`) num Linux com PREEMPT_RT, e verificar a temporização e a
  escalonabilidade.
- Ambiente: kernel [PREENCHER com `uname -r`, mostra `PREEMPT_RT`], CPU [PREENCHER com
  `lscpu | grep "Model name"` e o número de cores], gcc [PREENCHER com `gcc --version`].

### 2. Modelo e leis de controle (1 página)
- As eq. (1)–(3) da cinemática e da dinâmica, com u = [v ω]ᵀ.
- A linearização por realimentação τ = F⁻¹(v − f(u)), eq. (4), que leva a u̇ = v.
  - Tem det F ≈ 511,51, então a inversa existe.
- O PI, eq. (6), com Kp = 184 e Ki = 8464: polo duplo em −92 rad/s e zero em −46.
  - Sobressinal esperado de ≈ 13,5 % em ~22 ms no contínuo, um pouco maior com a
    amostragem a 2 ms.
  - Integral discreta: I(k) = I(k−1) + e·T, com T = 0,002 s.
- O controle de pose, eq. (8)–(13): transformação, coordenadas polares e leis de u_r.
- A referência: um círculo de raio 5/π (1 m/s, uma volta em 10 s). Em t = 10 s, o robô
  **inverte o sentido no mesmo círculo** (não é um "8").
- Fonte: `prj-concepts.md`, seções 1 a 4.

### 3. Arquitetura do software (1,5 página)
- **Tabela de tarefas** (letra, arquivo, período, prioridade, entradas e saídas): copiar
  de `prj-tickets.md`, "Visão geral".
- **Prioridades:** Rate Monotonic, com desempate pelo fluxo de dados.
- **Fluxo de dados:** o diagrama de `prj-tickets.md`.
- **Comunicação:** uma struct por variável compartilhada (valor + semáforo POSIX), só com
  `sem_wait`, como o professor recomendou.
  - Nunca há dois semáforos aninhados, então não há deadlock.
  - Copiar a tabela de seções críticas.
- **Tarefas não-RT (j):**
  - o logger esvazia a fila e grava `_y.dat` e `_x_r.dat`;
  - o display mostra t, y e x_r a cada 200 ms e lê apenas uma cópia mantida pelo logger.
- **Esqueleto comum das tarefas RT:**
  - espera até t0;
  - laço com `clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME)` sobre o alvo t0 + k·T,
    sem drift;
  - medição no início e no fim;
  - ler → calcular → escrever, com as contas fora das seções críticas.
- **Arquivos fonte:** a lista vai no Anexo A.

### 4. Decisões de implementação (1 página)
Todas estão justificadas em `prj-tickets.md`:
1. **Liberação síncrona** (t0 = agora + 500 ms; cada thread dorme até t0).
   - Motivação medida: sem ela, as threads criadas depois de t0 rodavam em rajada, a
     integral do PI acumulava (windup) e o pico de u₁ chegou a 1,42.
   - Pilha de 256 KiB, para que o `mlockall` não torne o `pthread_create` lento.
2. **Medição sem fila (estratégia A):** vetores pré-alocados e travados na memória, gravados
   depois do laço.
   - Três medidas por ativação: latência (`CLOCK_MONOTONIC`), computação
     (`CLOCK_THREAD_CPUTIME_ID`) e resposta.
3. **Tamanho da fila de log:** 120 registros/s × 20 s = 2400, e a fila tem 2500 posições.
   O `can_send` nunca bloqueia uma tarefa RT.
4. **Normalização de ângulos** (`wrap_angle`, em (−π, π]) no θ̄ e no α.
   - Sem ela, o salto de θ_r de 2π para −2π em t = 10 s fazia o robô se perder (erro de
     1,63 m na simulação, contra 0,17 m com ela).
   - **É uma decisão que não está no enunciado.**
5. **e, ψ e α numa única seção crítica**, para que a (h) nunca misture duas ativações da
   (g).
6. **Sem protocolo de teto:** só `sem_wait`, por recomendação do professor. A RTA mostra
   que o sistema é escalonável mesmo assim.

### 5. Resultados

#### 5.1 Trajetória, item 4 (1 página)
- As figuras são `results/one_core/figures/trajectory.png` (o plano) e `y_k.png`
  (x, y e θ no tempo, com as referências).
- Erro de posição depois de 5 s, com 1 core: **máximo de 0,173 m, médio de 0,122 m**. A
  simulação em Python das mesmas equações dá 0,173 e 0,122.
- Comentar:
  - o transitório inicial: x(0) = [0 1 0] está fora do círculo, e o robô converge em
    ~1 s;
  - até 10 s o robô anda **de ré** (u₁ < 0); depois da inversão, anda de frente;
  - o **θ não converge para θ_r**, porque θ_r é o ângulo polar do ponto no círculo, não a
    direção da tangente (θ_r ± π/2);
  - o "dente de serra" vem da referência, que muda em degraus a cada 50 ms.

#### 5.2 Tempos de computação e jitter, item 5 (1,5 página)
- Tabela de `results/one_core/figures/timing_statistics.csv`: média, variância, desvio,
  mínimo e máximo de C (computação) e de J (jitter de ativação), sem carga × com hackbench,
  por tarefa. Os números estão abaixo, em "Dados já medidos".
- Figura: `comp_time.png`.
- Comentar:
  - **C quase não muda com a carga.** É o tempo de CPU da própria ativação.
  - **J piora com a carga nas tarefas de prioridade menor.** O J máximo das tarefas de
    10 ms vai de ~30 para ~350 µs, e o desvio padrão da (i) vai de 4,7 para 17,4 µs.
  - **J médio em escada:** (b) 12,5 → (f) 16,8 → (g) 19,3 → (h) 21,7 → (i) 24,3 µs.
    Num core só, cada tarefa espera as de prioridade maior. É a precedência por
    prioridade funcionando.
  - **Zero deadlines perdidos** em todos os cenários.

#### 5.3 Política e prioridades, item 6 (½ página)
- A saída de `results/one_core/noload_ps.txt` e `load_ps.txt` **[PREENCHER: colar]**.
- Comentar:
  - as threads RT aparecem com policy `FF` e rtprio 55 a 90;
  - o logger e o display aparecem como `TS`;
  - a coluna `psr` mostra o core 0 em todas, com `taskset -c 0`;
  - o `%CPU` é baixo.

#### 5.4 Análise de escalonabilidade, item 7 (1,5 página)
- Fórmula: R_i = C_i + B_i + Σ_{j∈hp(i)} ⌈R_i/T_j⌉ C_j, com D = T e C = WCET medido (o
  máximo entre os cenários).
  - A (d) e a (e) têm a mesma prioridade e entram uma no hp da outra.
- **Bloqueio, em duas versões** (ver o docstring de `response_time_analysis` em
  `lab/plot_project.py`):
  - **B_single:** uma seção crítica de tarefa mais baixa, que é o limite com protocolo de
    teto;
  - **B_plain:** com semáforo comum, soma também o C das tarefas intermediárias, por
    causa da inversão de prioridade.
- A tabela é a `results/one_core/figures/rta.csv`.
  - U = 0,008.
  - Todas as tarefas são escalonáveis nas duas versões.
  - O maior R é ~30 µs, nos 50 ms da (i).
- **A RTA supõe liberação sem atraso.** O jitter de liberação medido (até ~575 µs, ver 5.5)
  entra como R = J + w. Mesmo assim, R fica abaixo do menor período (1 ms).
- **A RTA vale para um core.** Por isso a validação usa `taskset -c 0`.

#### 5.5 Latência e comparação com o cyclictest (½ página)
O parágrafo já está redigido. Usá-lo com pequenos ajustes:

> Executando em um único núcleo, o maior atraso de ativação foi de 569 µs na tarefa de
> dinâmica (prioridade 90, período de 1 ms). Isso ocorreu em três ativações consecutivas
> próximas de t = 19,1 s (135, 414 e 569 µs), enquanto a média foi de 4 µs. O tempo de
> computação dessas ativações permaneceu normal (≈ 0,4 µs), o que indica que o atraso
> ocorreu antes do início da execução, e não dentro da tarefa. Para isolar a causa,
> executou-se o `cyclictest` nas mesmas condições: `SCHED_FIFO` com prioridade 90, período
> de 1 ms, núcleo 0, `mlockall` e 20 s de duração. Ele mediu latência média de 2 µs e
> máxima de 694 µs, mesmo com os estados de economia de energia desabilitados
> (`/dev/cpu_dma_latency = 0`). Portanto, os picos são uma característica da plataforma
> (interrupções de firmware ou seções não-preemptíveis do kernel ou de drivers), e não do
> programa, cuja latência máxima ficou abaixo da referência do `cyclictest`. Mesmo somando
> esse atraso, o tempo de resposta máximo medido (575,6 µs) ficou abaixo do período de
> 1 ms, e nenhum deadline foi perdido.

#### 5.6 Um core × todos os cores (1 página): o resultado mais interessante
- Com todos os cores, também houve **zero deadlines perdidos**, mas o erro de posição foi
  de **1,71 m (máximo) e 0,58 m (médio)**, contra 0,17 e 0,12 m com um core.
- **Causa:**
  - as tarefas de 10 ms acordam no mesmo instante;
  - num core, a prioridade as executa em ordem, (b) → (f) → (g) → (h), e cada uma lê o
    valor recém-produzido;
  - em cores diferentes, elas rodam em paralelo, e cada uma lê o valor do período
    anterior;
  - isso soma ~20 ms de atraso na malha de pose.
- A simulação com esse atraso dá 1,74 m de erro máximo, o que confirma a causa.
- **Conclusão:** a prioridade (`SCHED_FIFO`) ordena a execução **por core**. Em
  multicore, a precedência implícita entre tarefas de mesmo período se perde.
  - Soluções possíveis (não implementadas): prender as threads RT num core
    (`pthread_attr_setaffinity_np`), usar offsets de liberação ou sincronizar
    explicitamente a cadeia (b → f → g → h).
- Usar as figuras de `results/all_cores/figures/` lado a lado com as de 1 core.
- Comentar também: com todos os cores, o C máximo foi ~3× maior (≈ 15 µs contra ≈ 5 µs).
  É um efeito provável de migração entre cores e de cache.

### 6. Conclusão (½ página)
- O sistema cumpre todos os deadlines, com e sem carga, num e em vários cores. U < 1 %.
- O controle segue a referência com erro de ~0,12 m (médio) quando a precedência é
  respeitada.
- Lições:
  - a liberação síncrona evita a rajada inicial e o windup;
  - normalizar ângulos;
  - em multicore, prioridade não implica ordem;
  - a latência máxima é dominada pela plataforma (cyclictest).
- Limitações:
  - não há protocolo de teto;
  - a manobra em t = 10 s é sensível ao atraso;
  - o θ não converge para θ_r, por definição da referência.

### Anexo A: arquivos fonte (entregues soltos no Moodle)
- `lab/main.c`
- `include/rt_tasks.h`, `include/buffer.h`, `include/calculus.h`
- `lib_rt_tasks/`: `new_gen_u.c`, `kinematics.c`, `gen_torque.c`, `gen_v_cmd_1.c`,
  `gen_v_cmd_2.c`, `gen_x_bar.c`, `gen_polar.c`, `gen_u_r.c`, `gen_x_r.c`, `logger.c`,
  `display.c`, `rt_utils.c`, `timing.c`, `timespec_utils.c`
- `lib_calculus/`: `derivate.c`, `next_x.c`, `inv_matrix.c`, `f_u.c`, `wrap_angle.c`
- `lib_buffer/buffer.c`
- Os Makefiles (o da raiz e os 4 dos subdiretórios)
- `lab/plot_project.py` e `lab/run_experiments.sh`

> ⚠️ Como os arquivos vão **soltos**, vários têm o mesmo nome (`Makefile`). Prefixe com o
> diretório ao enviar (ex.: `lib_rt_tasks_Makefile`) ou pergunte ao Felipe como o
> professor prefere.

---

## Dados já medidos (PC do lab, 06/12/2026)

### Um core (`taskset -c 0`), em µs

| Cenário | Tarefa | C média | C máx | J média | J desvio | J máx | Perdas |
|---|---|---|---|---|---|---|---|
| sem carga | a_dynamics | 0,35 | 1,59 | 4,06 | 5,15 | 568,56 | 0 |
| | c_torque | 0,26 | 2,60 | 5,83 | 5,20 | 571,07 | 0 |
| | d_v_cmd_1 | 0,26 | 2,13 | 7,82 | 6,03 | 572,72 | 0 |
| | e_v_cmd_2 | 0,26 | 2,84 | 9,34 | 6,12 | 575,03 | 0 |
| | b_kinematics | 2,46 | 4,88 | 12,49 | 2,50 | 21,96 | 0 |
| | f_x_bar | 0,74 | 1,52 | 16,83 | 3,37 | 29,11 | 0 |
| | g_polar | 0,64 | 1,47 | 19,32 | 3,89 | 32,69 | 0 |
| | h_u_r | 0,30 | 0,86 | 21,65 | 4,33 | 35,49 | 0 |
| | i_x_r | 0,72 | 1,38 | 24,33 | 4,75 | 38,09 | 0 |
| com carga | a_dynamics | 0,35 | 1,32 | 4,26 | 7,51 | 493,67 | 0 |
| | c_torque | 0,26 | 1,93 | 6,05 | 7,55 | 495,51 | 0 |
| | d_v_cmd_1 | 0,27 | 1,64 | 8,01 | 6,97 | 492,58 | 0 |
| | e_v_cmd_2 | 0,27 | 2,22 | 9,59 | 7,06 | 494,16 | 0 |
| | b_kinematics | 2,54 | 4,91 | 12,72 | 7,84 | 343,84 | 0 |
| | f_x_bar | 0,74 | 1,87 | 17,04 | 8,23 | 349,28 | 0 |
| | g_polar | 0,63 | 1,51 | 19,41 | 8,47 | 351,85 | 0 |
| | h_u_r | 0,30 | 1,25 | 21,72 | 8,72 | 353,99 | 0 |
| | i_x_r | 0,66 | 1,35 | 24,97 | 17,35 | 355,84 | 0 |

- A variância e o mínimo estão no CSV.
- O erro de posição depois de 5 s: máximo de 0,173 m, médio de 0,122 m.
- RTA: U = 0,008.

| Tarefa | C | B_single | R_single | B_plain | R_plain |
|---|---|---|---|---|---|
| a_dynamics | 1,6 | 4,9 | 6,5 | 12,5 | 14,1 |
| c_torque | 2,6 | 4,9 | 9,1 | 9,9 | 14,1 |
| d_v_cmd_1 | 2,1 | 4,9 | 14,1 | 9,5 | 18,7 |
| e_v_cmd_2 | 2,8 | 4,9 | 14,1 | 9,5 | 18,7 |
| b_kinematics | 4,9 | 10,0 | 24,1 | 16,0 | 30,1 |
| f_x_bar | 1,9 | 1,5 | 17,5 | 4,1 | 20,1 |
| g_polar | 1,5 | 1,2 | 18,7 | 1,2 | 18,7 |
| h_u_r | 1,2 | 0,0 | 18,7 | 0,0 | 18,7 |
| i_x_r | 1,4 | [PREENCHER: a saída foi cortada; ver `rta.csv`] | | | |

### Todos os cores (execução anterior), em µs
- Zero deadlines perdidos.
- Erro de posição depois de 5 s: máximo de 1,714 m, médio de 0,578 m.
- C máximo: ≈ 11 a 16 µs nas tarefas de 1 e 2 ms. J máximo: até 841 µs na (c), sem carga.
- RTA com esses C: U = 0,046, todas ok, maior R = 110 µs.
- Ao refazer a execução (passo 0), use os números novos de `results/all_cores/`.

### cyclictest (core 0, prioridade 90, 1 ms, 20 s)
`Min: 1  Avg: 2  Max: 694` µs, com `/dev/cpu_dma_latency` = 0.
