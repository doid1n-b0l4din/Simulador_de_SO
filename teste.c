#include "Arvore/sistema_arquivos.h"
#include <assert.h>
#include <ctype.h>
#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

_Static_assert(sizeof(Inode) <= sizeof(Bloco), "Inode nao cabe em um bloco");
_Static_assert(offsetof(Disco, blocos) % _Alignof(Bloco) == 0, "Blocos desalinhados para Inode");

static char *proximoToken(char **cursor)
{
    char *inicio;
    while (**cursor != '\0' && isspace((unsigned char)**cursor))
    {
        (*cursor)++;
    }
    if (**cursor == '\0')
    {
        return NULL;
    }
    inicio = *cursor;
    while (**cursor != '\0' && !isspace((unsigned char)**cursor))
    {
        (*cursor)++;
    }
    if (**cursor != '\0')
    {
        *(*cursor)++ = '\0';
    }
    return inicio;
}

static char *restoDaLinha(char **cursor)
{
    while (**cursor != '\0' && isspace((unsigned char)**cursor))
    {
        (*cursor)++;
    }
    char *resto = *cursor;
    size_t tamanho = strlen(resto);
    while (tamanho > 0 && isspace((unsigned char)resto[tamanho - 1]))
    {
        resto[--tamanho] = '\0';
    }
    return resto;
}

static bool analisarTamanho(const char *texto, size_t *tamanho)
{
    char *fim;
    unsigned long long valor;
    unsigned long long multiplicador = 1;

    if (texto == NULL || tamanho == NULL || texto[0] == '-')
    {
        return false;
    }
    errno = 0;
    valor = strtoull(texto, &fim, 10);
    if (errno != 0 || fim == texto)
    {
        return false;
    }

    char unidade[8];
    size_t indice = 0;
    while (*fim != '\0' && indice + 1 < sizeof(unidade))
    {
        unidade[indice++] = (char)toupper((unsigned char)*fim++);
    }
    unidade[indice] = '\0';
    if (*fim != '\0')
    {
        return false;
    }
    if (strcmp(unidade, "") == 0 || strcmp(unidade, "B") == 0)
    {
        multiplicador = 1;
    }
    else if (strcmp(unidade, "K") == 0 || strcmp(unidade, "KB") == 0 || strcmp(unidade, "KIB") == 0)
    {
        multiplicador = 1024;
    }
    else if (strcmp(unidade, "M") == 0 || strcmp(unidade, "MB") == 0 || strcmp(unidade, "MIB") == 0)
    {
        multiplicador = 1024 * 1024;
    }
    else
    {
        return false;
    }
    if (valor > SIZE_MAX / multiplicador)
    {
        return false;
    }
    *tamanho = (size_t)(valor * multiplicador);
    return true;
}

static bool analisarAlgoritmo(const char *texto, AlgoritmoEscalonamento *algoritmo)
{
    if (texto == NULL || algoritmo == NULL)
    {
        return false;
    }
    if (strcmp(texto, "fcfs") == 0)
    {
        *algoritmo = ESCALONAMENTO_FCFS;
    }
    else if (strcmp(texto, "sstf") == 0)
    {
        *algoritmo = ESCALONAMENTO_SSTF;
    }
    else if (strcmp(texto, "scan") == 0)
    {
        *algoritmo = ESCALONAMENTO_SCAN;
    }
    else if (strcmp(texto, "cscan") == 0 || strcmp(texto, "c-scan") == 0)
    {
        *algoritmo = ESCALONAMENTO_CSCAN;
    }
    else
    {
        return false;
    }
    return true;
}

static void imprimirStatusDisco(const Disco *disco)
{
    if (disco == NULL)
    {
        return;
    }
    printf("Tipo: %s | Algoritmo: %s | Requisicoes processadas: %llu | Movimento acumulado: %llu trilhas\n",
        disco->ssd_ativo ? "SSD" : "HDD", nomeAlgoritmoDisco(disco->algoritmo),
        (unsigned long long)disco->operacoes_io, (unsigned long long)disco->movimento_total);
    if (disco->ssd_ativo)
    {
        uint32_t minimo = UINT32_MAX;
        uint32_t maximo = 0;
        uint64_t soma = 0;
        size_t ocupadas = 0;
        for (size_t i = 0; i < TAMANHO_DISCO; i++)
        {
            uint32_t ciclos = disco->ciclos_apagamento[i];
            if (ciclos < minimo)
            {
                minimo = ciclos;
            }
            if (ciclos > maximo)
            {
                maximo = ciclos;
            }
            soma += ciclos;
            ocupadas += disco->pagina_ssd_ocupada[i] ? 1 : 0;
        }
        printf("Paginas fisicas ocupadas: %zu/%d | Ciclos de apagamento min/medio/max: %u/%.2f/%u\n",
            ocupadas, TAMANHO_DISCO, minimo,
            (double)soma / TAMANHO_DISCO, maximo);
        for (size_t logica = 0; logica < TAMANHO_DISCO; logica++)
        {
            uint32_t fisica = disco->pagina_logica_para_fisica[logica];
            if (fisica != UINT32_MAX)
            {
                printf("Pagina logica %zu -> fisica %u (apagamentos: %u)\n",
                    logica, fisica, disco->ciclos_apagamento[fisica]);
            }
        }
    }
}

static bool executarDemoSSD(void)
{
    uint32_t blocos[] = {1, 2, 3, 1, 2, 3, 1, 2, 3, 1, 2, 3};
    Disco simulacao = {0};
    simulacao.quantidade_blocos = TAMANHO_DISCO;
    simulacao.algoritmo = ESCALONAMENTO_SSTF;
    for (size_t i = 0; i < TAMANHO_DISCO; i++)
    {
        simulacao.pagina_logica_para_fisica[i] = UINT32_MAX;
    }
    if (!configurarSSD(&simulacao, true))
    {
        return false;
    }
    puts("\n--- DEMONSTRACAO SSD: PAGINAS E WEAR LEVELING ---");
    for (size_t lote = 0; lote < 2; lote++)
    {
        if (!processarOperacoesIO(&simulacao, blocos,
            sizeof(blocos) / sizeof(blocos[0]), true))
        {
            return false;
        }
    }
    imprimirStatusDisco(&simulacao);
    return true;
}

static bool executarDemoRaid(NivelRaid nivel, size_t disco_falho)
{
    ArranjoRaid raid;
    unsigned char original[MAX_DADOS_RAID5];
    unsigned char recuperado[MAX_DADOS_RAID5];
    size_t tamanho = nivel == RAID_1 ? TAMANHO_BLOCO : MAX_DADOS_RAID5;
    size_t tamanho_lido = 0;

    if (!inicializarRaid(&raid, nivel))
    {
        return false;
    }
    for (size_t i = 0; i < tamanho; i++)
    {
        original[i] = (unsigned char)('A' + i % 26);
    }
    if (!escreverRaid(&raid, original, tamanho))
    {
        puts("Falha ao gravar os dados no arranjo RAID.");
        return false;
    }

    printf("\n--- DEMONSTRACAO RAID %d ---\n",
        nivel == RAID_0 ? 0 : (nivel == RAID_1 ? 1 : 5));
    printf("Capacidade de dados: %zu bytes em %d discos fisicos.\n", tamanho, NUMERO_DISCOS_RAID);
    if (nivel == RAID_0)
    {
        puts("Distribuicao: striping de dados entre os discos (sem paridade).");
        puts("Disco 1: bloco de dados 1");
        puts("Disco 2: bloco de dados 2");
    }
    else if (nivel == RAID_1)
    {
        puts("Distribuicao: copia espelhada dos dados nos tres discos.");
    }
    else
    {
        puts("Disco 1: bloco de dados 1 (4 KiB)");
        puts("Disco 2: bloco de dados 2 (4 KiB)");
        puts("Disco 3: paridade XOR(Disco 1, Disco 2)");
    }

    if (disco_falho > 0)
    {
        if (!definirFalhaRaid(&raid, disco_falho - 1, true))
        {
            puts("Numero do disco invalido; use um valor entre 1 e 3.");
            return false;
        }
        printf("\n[FALHA SIMULADA] Falha forcada no disco %zu.\n", disco_falho);
        if (nivel == RAID_5 && disco_falho <= 2)
        {
            printf("Reconstruindo os dados do disco %zu com XOR entre o outro bloco de dados e a paridade.\n",
                disco_falho);
        }
        else if (nivel == RAID_1)
        {
            puts("Leitura redirecionada para uma copia espelhada saudavel.");
        }
    }

    if (!lerRaid(&raid, recuperado, sizeof(recuperado), &tamanho_lido))
    {
        puts("Leitura indisponivel: o nivel RAID nao tolera esta falha.");
        return true;
    }
    if (tamanho_lido != tamanho || memcmp(original, recuperado, tamanho) != 0)
    {
        puts("Falha ao validar os dados recuperados.");
        return false;
    }
    puts("Leitura/recuperacao: OK (dados identicos ao original).");
    return true;
}

static void imprimirAjuda(void)
{
    puts("Comandos:");
    puts("  mkdir PATH                    cria um diretorio");
    puts("  create PATH --size TAMANHO    cria arquivo (ex.: 10KB, 512B)");
    puts("  ls [PATH]                     lista diretorio");
    puts("  tree [PATH]                   mostra a arvore hierarquica");
    puts("  cd PATH | pwd                 navega e mostra o diretorio atual");
    puts("  read PATH | read_file PATH    le o conteudo do arquivo");
    puts("  write PATH TEXTO              write_file tambem e aceito");
    puts("  resize PATH TAMANHO           altera o tamanho do arquivo");
    puts("  update PATH TEXTO             atualiza o conteudo do arquivo");
    puts("  rm PATH | rmdir PATH          remove arquivo ou diretorio vazio");
    puts("  fs_status [--details]         mostra uso, mapa e fragmentacao");
    puts("  disk_algo fcfs|sstf|scan|cscan seleciona algoritmo HDD");
    puts("  disk_demo [ALGORITMO]         demonstra fila e deslocamento do braco");
    puts("  disk_status                   mostra estatisticas HDD/SSD");
    puts("  storage hdd|ssd               seleciona o modelo de armazenamento");
    puts("  ssd_demo                      demonstra paginas e wear leveling");
    puts("  raid_demo 0|1|5 [DISCO_FALHO] testa distribuicao e tolerancia a falhas");
    puts("  help | exit                   mostra ajuda ou encerra");
}

static void listarEntrada(const Entrada *entrada)
{
    if (entrada->inode.tipo == ARQUIVO)
    {
        printf("%s\t%zu bytes\t[ARQ]\n", entrada->nome, entrada->inode.tamanho);
        return;
    }
    for (const Entrada *filho = entrada->primeiro_filho; filho != NULL; filho = filho->proximo_irmao)
    {
        if (filho->inode.tipo == DIRETORIO)
        {
            printf("%s/\t[DIR]\n", filho->nome);
        }
        else
        {
            printf("%s\t%zu bytes\t[ARQ]\n", filho->nome, filho->inode.tamanho);
        }
    }
}

static void imprimirConteudo(const unsigned char *dados, size_t tamanho)
{
    for (size_t i = 0; i < tamanho; i++)
    {
        unsigned char caractere = dados[i];
        if (caractere == '\n' || caractere == '\t' || isprint(caractere))
        {
            putchar(caractere);
        }
        else
        {
            printf("\\x%02X", caractere);
        }
    }
    if (tamanho == 0)
    {
        puts("[arquivo vazio]");
    }
    else if (dados[tamanho - 1] != '\n')
    {
        putchar('\n');
    }
}

static bool executarComando(SistemaArquivos *sistema, char *linha)
{
    char *cursor = linha;
    char *comando = proximoToken(&cursor);
    char *argumento;

    if (comando == NULL)
    {
        return true;
    }
    if (strcmp(comando, "help") == 0)
    {
        imprimirAjuda();
        return true;
    }
    if (strcmp(comando, "exit") == 0 || strcmp(comando, "quit") == 0)
    {
        return false;
    }
    if (strcmp(comando, "pwd") == 0)
    {
        imprimirCaminhoAtual(sistema);
        return true;
    }
    if (strcmp(comando, "fs_status") == 0)
    {
        argumento = proximoToken(&cursor);
        imprimirStatus(sistema, argumento != NULL && strcmp(argumento, "--details") == 0);
        return true;
    }
    if (strcmp(comando, "disk_status") == 0)
    {
        imprimirStatusDisco(sistema->disco);
        return true;
    }
    if (strcmp(comando, "disk_demo") == 0)
    {
        argumento = proximoToken(&cursor);
        AlgoritmoEscalonamento algoritmo;
        if (argumento != NULL && !analisarAlgoritmo(argumento, &algoritmo))
        {
            puts("Algoritmo invalido. Use fcfs, sstf, scan ou cscan.");
        }
        else
        {
            if (argumento != NULL)
            {
                configurarEscalonamento(sistema->disco, algoritmo);
            }
            imprimirDemoEscalonamento(sistema->disco);
        }
        return true;
    }
    if (strcmp(comando, "disk_algo") == 0)
    {
        argumento = proximoToken(&cursor);
        AlgoritmoEscalonamento algoritmo;
        bool sucesso = analisarAlgoritmo(argumento, &algoritmo) &&
            configurarEscalonamento(sistema->disco, algoritmo);
        puts(sucesso ? "Algoritmo de escalonamento atualizado." :
            "Uso: disk_algo fcfs|sstf|scan|cscan");
        return true;
    }
    if (strcmp(comando, "storage") == 0)
    {
        argumento = proximoToken(&cursor);
        bool sucesso = argumento != NULL &&
            (strcmp(argumento, "hdd") == 0 || strcmp(argumento, "ssd") == 0) &&
            configurarSSD(sistema->disco, strcmp(argumento, "ssd") == 0);
        puts(sucesso ? "Modelo de armazenamento atualizado." : "Uso: storage hdd|ssd");
        return true;
    }
    if (strcmp(comando, "ssd_demo") == 0)
    {
        puts(executarDemoSSD() ? "Demonstracao SSD concluida." :
            "Falha na demonstracao SSD.");
        return true;
    }
    if (strcmp(comando, "raid_demo") == 0)
    {
        argumento = proximoToken(&cursor);
        char *falha_texto = proximoToken(&cursor);
        size_t falha = 0;
        if (falha_texto != NULL)
        {
            char *fim;
            unsigned long valor = strtoul(falha_texto, &fim, 10);
            if (*fim != '\0' || valor > NUMERO_DISCOS_RAID)
            {
                puts("Numero do disco invalido; use um valor entre 1 e 3.");
                return true;
            }
            falha = (size_t)valor;
        }
        if (argumento == NULL || strlen(argumento) != 1 ||
            (argumento[0] != '0' && argumento[0] != '1' && argumento[0] != '5'))
        {
            puts("Uso: raid_demo 0|1|5 [DISCO_FALHO]");
            return true;
        }
        NivelRaid nivel = argumento[0] == '0' ? RAID_0 :
            (argumento[0] == '1' ? RAID_1 : RAID_5);
        if (falha == 0 && nivel == RAID_5)
        {
            falha = 2;
        }
        executarDemoRaid(nivel, falha);
        return true;
    }
    if (strcmp(comando, "tree") == 0)
    {
        argumento = proximoToken(&cursor);
        Entrada *entrada = argumento == NULL ? sistema->raiz : resolverCaminho(sistema, argumento);
        if (entrada == NULL)
        {
            puts("Caminho nao encontrado.");
        }
        else
        {
            imprimirArvore(entrada, 0);
        }
        return true;
    }
    if (strcmp(comando, "ls") == 0)
    {
        argumento = proximoToken(&cursor);
        Entrada *entrada = argumento == NULL ? sistema->diretorio_atual : resolverCaminho(sistema, argumento);
        if (entrada == NULL)
        {
            puts("Caminho nao encontrado.");
        }
        else
        {
            listarEntrada(entrada);
        }
        return true;
    }

    argumento = proximoToken(&cursor);
    if (strcmp(comando, "mkdir") == 0)
    {
        puts(criarDiretorio(sistema, argumento) ? "Diretorio criado." : "Nao foi possivel criar diretorio.");
    }
    else if (strcmp(comando, "create") == 0)
    {
        char *tamanho_texto = proximoToken(&cursor);
        size_t tamanho = 0;
        if (tamanho_texto != NULL && strcmp(tamanho_texto, "--size") == 0)
        {
            tamanho_texto = proximoToken(&cursor);
        }
        if (argumento == NULL || tamanho_texto == NULL || !analisarTamanho(tamanho_texto, &tamanho))
        {
            puts("Uso: create PATH [--size] TAMANHO");
        }
        else
        {
            puts(criarArquivo(sistema, argumento, tamanho) ? "Arquivo criado." : "Nao foi possivel criar arquivo.");
        }
    }
    else if (strcmp(comando, "cd") == 0)
    {
        puts(mudarDiretorio(sistema, argumento) ? "Diretorio alterado." : "Diretorio nao encontrado.");
    }
    else if (strcmp(comando, "read") == 0 || strcmp(comando, "read_file") == 0)
    {
        unsigned char *dados = NULL;
        size_t tamanho = 0;
        if (lerArquivo(sistema, argumento, &dados, &tamanho))
        {
            imprimirConteudo(dados, tamanho);
            free(dados);
        }
        else
        {
            puts("Nao foi possivel ler o arquivo.");
        }
    }
    else if (strcmp(comando, "write") == 0 || strcmp(comando, "write_file") == 0 ||
        strcmp(comando, "update") == 0)
    {
        char *texto = restoDaLinha(&cursor);
        bool sucesso = argumento != NULL && escreverArquivo(sistema, argumento,
            (const unsigned char *)texto, strlen(texto));
        puts(sucesso ? "Arquivo atualizado." : "Nao foi possivel atualizar arquivo.");
    }
    else if (strcmp(comando, "resize") == 0)
    {
        char *tamanho_texto = proximoToken(&cursor);
        size_t tamanho;
        bool sucesso = argumento != NULL && analisarTamanho(tamanho_texto, &tamanho) &&
            redimensionarCaminho(sistema, argumento, tamanho);
        puts(sucesso ? "Tamanho atualizado." : "Nao foi possivel redimensionar arquivo.");
    }
    else if (strcmp(comando, "rm") == 0 || strcmp(comando, "delete") == 0)
    {
        puts(removerArquivo(sistema, argumento) ? "Arquivo removido." : "Nao foi possivel remover arquivo.");
    }
    else if (strcmp(comando, "rmdir") == 0)
    {
        puts(removerDiretorio(sistema, argumento) ? "Diretorio removido." : "Diretorio inexistente ou nao vazio.");
    }
    else
    {
        puts("Comando desconhecido. Digite 'help'.");
    }
    return true;
}

static void executarTestes(void)
{
    Disco *disco = criarDisco();
    SistemaArquivos sistema;
    assert(disco != NULL);
    assert(inicializarSistemaArquivos(&sistema, disco));
    assert(disco->papeis_blocos[0] == TIPO_BLOCO_INODE);

    char comando_sem_tamanho[] = "create /sem-tamanho";
    assert(executarComando(&sistema, comando_sem_tamanho));
    assert(resolverCaminho(&sistema, "/sem-tamanho") == NULL);

    assert(criarDiretorio(&sistema, "/sistema"));
    assert(criarDiretorio(&sistema, "/sistema/logs"));
    assert(!criarDiretorio(&sistema, "/sistema"));
    assert(criarArquivo(&sistema, "/sistema/logs/app.log", 10 * 1024));
    Entrada *arquivo = resolverCaminho(&sistema, "/sistema/logs/app.log");
    assert(arquivo != NULL && arquivo->inode.tamanho == 10 * 1024);
    assert(disco->papeis_blocos[arquivo->inode.bloco_indice] == TIPO_BLOCO_INDICE);

    uint32_t bloco_um = disco->blocos[arquivo->inode.bloco_indice].tamanho[0];
    uint32_t bloco_dois = disco->blocos[arquivo->inode.bloco_indice].tamanho[1];
    uint32_t bloco_tres = disco->blocos[arquivo->inode.bloco_indice].tamanho[2];
    assert(disco->papeis_blocos[bloco_um] == TIPO_BLOCO_DADO);
    assert(disco->papeis_blocos[bloco_dois] == TIPO_BLOCO_DADO);
    assert(disco->papeis_blocos[bloco_tres] == TIPO_BLOCO_DADO);
    assert(3 * sizeof(Bloco) - arquivo->inode.tamanho == 2 * 1024);

    assert(mudarDiretorio(&sistema, "/sistema"));
    assert(resolverCaminho(&sistema, "logs/./app.log") == arquivo);
    assert(resolverCaminho(&sistema, "../sistema/logs/app.log") == arquivo);
    assert(!criarArquivo(&sistema, "/sem-espaco.bin", TAMANHO_DISCO * sizeof(Bloco)));

    const unsigned char texto[] = "teste de leitura";
    assert(escreverArquivo(&sistema, "logs/app.log", texto, sizeof(texto) - 1));
    assert(configurarSSD(disco, true));
    uint32_t bloco_logico = disco->blocos[arquivo->inode.bloco_indice].tamanho[0];
    assert(escreverArquivo(&sistema, "logs/app.log", texto, sizeof(texto) - 1));
    uint32_t pagina_anterior = disco->pagina_logica_para_fisica[bloco_logico];
    assert(pagina_anterior != UINT32_MAX);
    assert(escreverArquivo(&sistema, "logs/app.log", texto, sizeof(texto) - 1));
    assert(disco->pagina_logica_para_fisica[bloco_logico] != pagina_anterior);
    assert(disco->ciclos_apagamento[pagina_anterior] == 1);
    assert(configurarSSD(disco, false));
    unsigned char *lido = NULL;
    size_t tamanho_lido = 0;
    assert(lerArquivo(&sistema, "/sistema/logs/app.log", &lido, &tamanho_lido));
    assert(tamanho_lido == sizeof(texto) - 1);
    assert(memcmp(lido, texto, tamanho_lido) == 0);
    free(lido);

    assert(configurarEscalonamento(disco, ESCALONAMENTO_SSTF));
    uint64_t movimento_antes = disco->movimento_total;
    assert(imprimirDemoEscalonamento(disco));
    assert(disco->movimento_total - movimento_antes == 208);
    assert(configurarEscalonamento(disco, ESCALONAMENTO_FCFS));
    movimento_antes = disco->movimento_total;
    assert(imprimirDemoEscalonamento(disco));
    assert(disco->movimento_total - movimento_antes == 469);
    assert(configurarEscalonamento(disco, ESCALONAMENTO_SCAN));
    movimento_antes = disco->movimento_total;
    assert(imprimirDemoEscalonamento(disco));
    assert(disco->movimento_total - movimento_antes == 331);
    assert(configurarEscalonamento(disco, ESCALONAMENTO_CSCAN));
    movimento_antes = disco->movimento_total;
    assert(imprimirDemoEscalonamento(disco));
    assert(disco->movimento_total - movimento_antes == 382);

    ArranjoRaid raid;
    unsigned char dados_raid[MAX_DADOS_RAID5];
    unsigned char dados_recuperados[MAX_DADOS_RAID5];
    size_t tamanho_recuperado = 0;
    for (size_t i = 0; i < sizeof(dados_raid); i++)
    {
        dados_raid[i] = (unsigned char)(i % 251);
    }
    assert(inicializarRaid(&raid, RAID_5));
    assert(escreverRaid(&raid, dados_raid, sizeof(dados_raid)));
    assert(definirFalhaRaid(&raid, 1, true));
    assert(lerRaid(&raid, dados_recuperados, sizeof(dados_recuperados), &tamanho_recuperado));
    assert(tamanho_recuperado == sizeof(dados_raid));
    assert(memcmp(dados_raid, dados_recuperados, sizeof(dados_raid)) == 0);

    assert(inicializarRaid(&raid, RAID_1));
    assert(escreverRaid(&raid, dados_raid, TAMANHO_BLOCO));
    assert(definirFalhaRaid(&raid, 0, true));
    assert(lerRaid(&raid, dados_recuperados, sizeof(dados_recuperados), &tamanho_recuperado));
    assert(tamanho_recuperado == TAMANHO_BLOCO);
    assert(memcmp(dados_raid, dados_recuperados, TAMANHO_BLOCO) == 0);

    assert(inicializarRaid(&raid, RAID_0));
    assert(escreverRaid(&raid, dados_raid, sizeof(dados_raid)));
    assert(definirFalhaRaid(&raid, 1, true));
    assert(!lerRaid(&raid, dados_recuperados, sizeof(dados_recuperados), &tamanho_recuperado));

    assert(redimensionarCaminho(&sistema, "/sistema/logs/app.log", 5000));
    assert(arquivo->inode.tamanho == 5000);
    assert(!removerDiretorio(&sistema, "/sistema/logs"));
    assert(removerArquivo(&sistema, "/sistema/logs/app.log"));
    assert(disco->pagina_logica_para_fisica[bloco_logico] == UINT32_MAX);
    assert(removerDiretorio(&sistema, "/sistema/logs"));
    assert(removerDiretorio(&sistema, "/sistema"));

    for (size_t i = 1; i < disco->quantidade_blocos; i++)
    {
        assert(!disco->bitmap[i]);
        assert(disco->papeis_blocos[i] == TIPO_BLOCO_LIVRE);
    }
    destruirSistemaArquivos(&sistema);
    for (size_t i = 0; i < disco->quantidade_blocos; i++)
    {
        assert(!disco->bitmap[i]);
    }
    free(disco);
    puts("Todos os testes do sistema de arquivos passaram.");
}

int main(int argc, char **argv)
{
    if (argc == 2 && strcmp(argv[1], "--test") == 0)
    {
        executarTestes();
        return 0;
    }

    Disco *disco = criarDisco();
    SistemaArquivos sistema;
    char linha[2048];
    if (disco == NULL || !inicializarSistemaArquivos(&sistema, disco))
    {
        fputs("Falha ao inicializar o simulador.\n", stderr);
        free(disco);
        return EXIT_FAILURE;
    }

    puts("Simulador de sistema de arquivos. Digite 'help' para os comandos.");
    while (printf("fs> "), fflush(stdout), fgets(linha, sizeof(linha), stdin) != NULL)
    {
        linha[strcspn(linha, "\r\n")] = '\0';
        if (!executarComando(&sistema, linha))
        {
            break;
        }
    }

    destruirSistemaArquivos(&sistema);
    free(disco);
    return EXIT_SUCCESS;
}