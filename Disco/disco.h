#ifndef DISCO_H
#define DISCO_H
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#define TAMANHO_DISCO 16 //(1024*256)  //1GB de disco, como cada bloco tem 4KB logo multiplica-se por 256, que da 1MB, que multiplicado por 1024 da 1GB

// Como o tamanho do bloco deve ser fixo, logo defino ele como um array em tempo de compilação, não como um ponteiro com malloc em tempo de execução. Estou usando uint32_t (unsinged int 32-bits) pois dependendo da arquitetura, int pode não possuir 4 bytes
typedef struct bloco 
{
    uint32_t tamanho[1024];
}Bloco;

typedef struct disco
{
    // Lembrar-se do padding, o maior atributo sempre vem antes já que é múltiplo do menor atributo, logo o compilador não faz padding
    size_t quantidade_blocos;
    bool bitmap[TAMANHO_DISCO];
    Bloco blocos[TAMANHO_DISCO];
}Disco;

Bloco criarbloco();
Disco *criarDisco();
#endif