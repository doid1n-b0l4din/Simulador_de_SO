#ifndef DISCO_H
#define DISCO_H
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#define TAMANHO_DISCO 16 // 16 blocos de 4 KiB totalizam 64 KiB

// Como o tamanho do bloco deve ser fixo, logo defino ele como um array em tempo de compilação, não como um ponteiro com malloc em tempo de execução. Estou usando uint32_t (unsinged int 32-bits) pois dependendo da arquitetura, int pode não possuir 4 bytes
typedef struct bloco 
{
    uint32_t tamanho[1024];
}Bloco;

typedef enum papel_bloco
{
    TIPO_BLOCO_LIVRE,
    TIPO_BLOCO_INODE,
    TIPO_BLOCO_INDICE,
    TIPO_BLOCO_DADO
} PapelBloco;

typedef struct disco
{
    // Lembrar-se do padding, o maior atributo sempre vem antes já que é múltiplo do menor atributo, logo o compilador não faz padding
    size_t quantidade_blocos;
    bool bitmap[TAMANHO_DISCO];
    PapelBloco papeis_blocos[TAMANHO_DISCO];
    uint32_t donos_blocos[TAMANHO_DISCO];
    Bloco blocos[TAMANHO_DISCO];
}Disco;

Bloco criarbloco();
Disco *criarDisco();
#endif