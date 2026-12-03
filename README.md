# Simulador de Sistema de Arquivos e Disco

Simulador didatico em C que integra o sistema de arquivos em blocos com E/S de disco, escalonamento de requisicoes, traducao de paginas SSD e arranjos RAID.

## Compilar e testar

No Windows, com GCC:

```powershell
gcc -std=c11 -Wall -Wextra -Wpedantic teste.c Arvore\crud_arvore.c Disco\crud_disco.c Alocador\Alocador.c -o simulador.exe
.\simulador.exe --test
.\simulador.exe
```

## Integracao com o sistema de arquivos

Os comandos `read PATH` e `write PATH TEXTO` geram uma requisicao por bloco de dados acessado. No modo HDD, cada bloco e convertido em trilha e atendido pelo algoritmo selecionado; o simulador exibe a fila, a ordem de atendimento e o movimento do braco. Exemplo:

```text
create /sistema/log.txt --size 4KB
write /sistema/log.txt Novo Registro
read /sistema/log.txt
```

## Escalonamento HDD

Algoritmos disponiveis: FCFS, SSTF, SCAN e C-SCAN. O disco possui 200 trilhas; a demonstracao usa a fila `[98, 183, 37, 122, 14]` e cabeca na trilha 53.

```text
disk_demo sstf
disk_algo scan
disk_demo
disk_status
```

O exemplo SSTF resulta em `53 -> 37 -> 14 -> 98 -> 122 -> 183`, totalizando 208 trilhas.

## SSD e wear leveling

O SSD substitui o deslocamento do braco por traducao de pagina logica para pagina fisica. Gravacoes realocam paginas e atualizam os ciclos de apagamento; `disk_status` exibe o mapa e as estatisticas. `ssd_demo` executa uma demonstracao isolada sem alterar o estado dos arquivos.

```text
storage ssd
write /sistema/log.txt Registro atualizado
disk_status
storage hdd
ssd_demo
```

## RAID

`raid_demo` grava e verifica dados em tres discos: RAID 0 distribui os dados sem tolerancia a falhas, RAID 1 espelha os dados e RAID 5 distribui dados com paridade XOR. No RAID 5, a falha no disco 2 e simulada por padrao; opcionalmente, indique outro disco (1 a 3).

```text
raid_demo 5
raid_demo 1 1
raid_demo 0 2
```

O RAID 5 suporta ate 8 KiB nesta demonstracao e reconstrui um bloco de dados quando um disco falha. RAID 1 demonstra espelhamento de ate 4 KiB; RAID 0 demonstra distribuicao de ate 12 KiB.

## Repositorio

Codigo-fonte: https://github.com/doid1n-b0l4din/Simulador_de_SO
