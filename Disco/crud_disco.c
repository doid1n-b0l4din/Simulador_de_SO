#include "disco.h"
#include <stdlib.h>

Bloco criarbloco() //Blocos são criados na stack
{
    Bloco novoBloco = {0}; 
    return novoBloco;
}

Disco *criarDisco() //Discos são criados no heap
{
    Disco *novoDisco = malloc(sizeof(Disco));
    if (novoDisco == NULL)
    {
        goto disco_null;
    }

    (*novoDisco).quantidade_blocos = TAMANHO_DISCO;

    for (size_t i = 0; i < (*novoDisco).quantidade_blocos; i++)
    {
        (*novoDisco).blocos[i] = criarbloco();
        (*novoDisco).bitmap[i] = false;
        (*novoDisco).papeis_blocos[i] = TIPO_BLOCO_LIVRE;
        (*novoDisco).donos_blocos[i] = UINT32_MAX;
    }

    disco_null:
    return novoDisco;
}

//Sugestões de otimizações para versões futuras:
// - Não usar uma função de criar bloco, mas criar diretamente o bloco dentro do índice utilizando calloc