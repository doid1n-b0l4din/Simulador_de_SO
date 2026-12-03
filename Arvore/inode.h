#ifndef INODE_H
#define INODE_H
#include "../Disco/disco.h"

enum tipoInode
{
    ARQUIVO,
    DIRETORIO
};

typedef struct inode
{
    // Lembrar-se do padding, o maior atributo sempre vem antes já que é múltiplo do menor atributo, logo o compilador não faz padding
    size_t tamanho;
    enum tipoInode tipo;
    uint32_t posicoes_blocos[(sizeof(Bloco) - (sizeof(enum tipoInode) + sizeof(size_t))) / sizeof(uint32_t)]; // estou usando uint32_t para garantir que não vai quebrar em arquiteturas em que um int tem 16 bits
} Inode;

/* Para um inode caber em um bloco, o array de posicoes_bloco tem que ter o tamanho máximo de um bloco menos o tamanho dos atributos do Inode
    Como cada posição desse array tem tamanho 4, ou seja, o tamanho de um uint32_t, logo, para calcular o tamanho dos dois outros atributos eu preciso somar o tamanho deles, com sizeof, e dividir pelo tamanho de uint32_t, esse é o valor que eles ocupam no array
    */
    
#endif
