#ifndef SISTEMA_ARQUIVOS_H
#define SISTEMA_ARQUIVOS_H
#include "inode.h"
#include "../Disco/disco.h"

typedef struct entrada_arquivo
{
    char nome[TAMANHO_MAX_NOME];
    uint32_t id;
    Inode inode;
    struct entrada_arquivo *pai;
    struct entrada_arquivo *primeiro_filho;
    struct entrada_arquivo *proximo_irmao;
} Entrada;

typedef struct sistema_arquivos
{
    Disco *disco;
    Entrada *raiz;
    Entrada *diretorio_atual;
    uint32_t proximo_id;
} SistemaArquivos;


bool inicializarSistemaArquivos(SistemaArquivos *sistema, Disco *disco);
void destruirSistemaArquivos(SistemaArquivos *sistema);
Entrada *resolverCaminho(SistemaArquivos *sistema, const char *caminho);
bool criarDiretorio(SistemaArquivos *sistema, const char *caminho);
bool criarArquivo(SistemaArquivos *sistema, const char *caminho, size_t tamanho);
bool lerArquivo(SistemaArquivos *sistema, const char *caminho, unsigned char **dados, size_t *tamanho);
bool escreverArquivo(SistemaArquivos *sistema, const char *caminho, const unsigned char *dados, size_t tamanho);
bool redimensionarCaminho(SistemaArquivos *sistema, const char *caminho, size_t novo_tamanho);
bool removerArquivo(SistemaArquivos *sistema, const char *caminho);
bool removerDiretorio(SistemaArquivos *sistema, const char *caminho);
bool mudarDiretorio(SistemaArquivos *sistema, const char *caminho);
void imprimirArvore(const Entrada *entrada, size_t profundidade);
void imprimirCaminhoAtual(const SistemaArquivos *sistema);
void imprimirStatus(const SistemaArquivos *sistema, bool detalhes);

#endif