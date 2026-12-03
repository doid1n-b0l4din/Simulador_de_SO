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

static void imprimirAjuda(void)
{
    puts("Comandos:");
    puts("  mkdir PATH                    cria um diretorio");
    puts("  create PATH --size TAMANHO    cria arquivo (ex.: 10KB, 512B)");
    puts("  ls [PATH]                     lista diretorio");
    puts("  tree [PATH]                   mostra a arvore hierarquica");
    puts("  cd PATH | pwd                 navega e mostra o diretorio atual");
    puts("  read PATH                     le o conteudo do arquivo");
    puts("  write PATH TEXTO              substitui o conteudo do arquivo");
    puts("  resize PATH TAMANHO           altera o tamanho do arquivo");
    puts("  update PATH TEXTO             atualiza o conteudo do arquivo");
    puts("  rm PATH | rmdir PATH          remove arquivo ou diretorio vazio");
    puts("  fs_status [--details]         mostra uso, mapa e fragmentacao");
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
    else if (strcmp(comando, "read") == 0)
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
    else if (strcmp(comando, "write") == 0 || strcmp(comando, "update") == 0)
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
    unsigned char *lido = NULL;
    size_t tamanho_lido = 0;
    assert(lerArquivo(&sistema, "/sistema/logs/app.log", &lido, &tamanho_lido));
    assert(tamanho_lido == sizeof(texto) - 1);
    assert(memcmp(lido, texto, tamanho_lido) == 0);
    free(lido);

    assert(redimensionarCaminho(&sistema, "/sistema/logs/app.log", 5000));
    assert(arquivo->inode.tamanho == 5000);
    assert(!removerDiretorio(&sistema, "/sistema/logs"));
    assert(removerArquivo(&sistema, "/sistema/logs/app.log"));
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