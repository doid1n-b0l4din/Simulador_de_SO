#ifndef INODE_H
#define INODE_H
#include "../Disco/disco.h"
#include <stdbool.h>

#define BLOCO_NAO_ALOCADO UINT32_MAX
#define TAMANHO_MAX_NOME 64
#define TAMANHO_MAX_CAMINHO 512

enum tipoInode
{
    ARQUIVO,
    DIRETORIO
};

typedef struct inode
{
    size_t tamanho;
    enum tipoInode tipo;
    uint32_t id;
    uint32_t bloco_indice;
} Inode;


Inode criarInode(enum tipoInode tipo, size_t tamanho);
bool reservarBlocosLivres(Disco *disco, Inode *inode);
bool LiberarBlocos(Disco *disco, Inode *inode);
bool redimensionarArquivo(Disco *disco, Inode *inode, size_t novo_tamanho);

#endif
