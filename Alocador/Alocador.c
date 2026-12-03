#include "disco.h"
#include "../Arvore/inode.h"

int reservarBlocosLivres(Disco *disco, int qtd_a_reservar)
{
    int i; 
    int blocosReservados[qtd_a_reservar];

    if (qtd_a_reservar > (sizeof(Bloco) - (sizeof(enum tipoInode) + sizeof(size_t))) / sizeof(uint32_t))
    {
        printf("Nehuma quantidade de blocos foi reservada pois o número é maior do que o permitido dentro de um Inode, retornando NULL");
        goto return_NULL;
    }

    while (i < TAMANHO_DISCO && disco -> bitmap[i] == true)
    {
        i++;
    } 

    for (int j = 0; j < qtd_a_reservar; j++) 
    {
        blocosReservados[j] = i;
        disco -> bitmap[i] = true;
        i++; j++;
    }
    
    return_NULL:
    return blocosReservados;
}

void LiberarBlocos(Disco *disco, uint32_t blocos_a_liberar[]) // Deve-se passar como argumento Inode.posicoes_blocos
{
    blocos_a_liberar
} 