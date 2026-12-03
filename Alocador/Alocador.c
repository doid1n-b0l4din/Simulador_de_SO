#include "../Disco/disco.h"
#include "../Arvore/inode.h"
#include <stddef.h>
#include <stdint.h>
#include <string.h>

static bool calcularQuantidadeBlocos(size_t tamanho, size_t *quantidade)
{
    if (quantidade == NULL)
    {
        return false;
    }

    *quantidade = tamanho / sizeof(Bloco);
    if (tamanho % sizeof(Bloco) != 0)
    {
        (*quantidade)++;
    }

    return true;
}

static bool validarDisco(const Disco *disco)
{
    return disco != NULL && disco->quantidade_blocos <= TAMANHO_DISCO;
}

static PapelBloco papelIndice(const Inode *inode)
{
    return inode->tipo == DIRETORIO ? TIPO_BLOCO_INODE : TIPO_BLOCO_INDICE;
}

static bool validarBlocoIndice(const Disco *disco, const Inode *inode)
{
    return inode->bloco_indice < disco->quantidade_blocos &&
        disco->bitmap[inode->bloco_indice] &&
        disco->papeis_blocos[inode->bloco_indice] == papelIndice(inode) &&
        disco->donos_blocos[inode->bloco_indice] == inode->id;
}

static void liberarBlocoFisico(Disco *disco, uint32_t indice)
{
    liberarPaginaSSD(disco, indice);
    disco->blocos[indice] = (Bloco){0};
    disco->bitmap[indice] = false;
    disco->papeis_blocos[indice] = TIPO_BLOCO_LIVRE;
    disco->donos_blocos[indice] = BLOCO_NAO_ALOCADO;
}

bool reservarBlocosLivres(Disco *disco, Inode *inode)
{
    size_t quantidade_dados = 0;
    size_t quantidade_total;
    uint32_t indices[TAMANHO_DISCO];
    size_t encontrados = 0;

    if (!validarDisco(disco) || inode == NULL || inode->bloco_indice != BLOCO_NAO_ALOCADO ||
        (inode->tipo != ARQUIVO && inode->tipo != DIRETORIO))
    {
        return false;
    }

    if (inode->tipo == ARQUIVO && !calcularQuantidadeBlocos(inode->tamanho, &quantidade_dados))
    {
        return false;
    }

    if (quantidade_dados >= sizeof(Bloco) / sizeof(uint32_t))
    {
        return false;
    }
    quantidade_total = quantidade_dados + 1;

    for (size_t i = 0; i < disco->quantidade_blocos && encontrados < quantidade_total; i++)
    {
        if (!disco->bitmap[i])
        {
            indices[encontrados] = (uint32_t)i;
            encontrados++;
        }
    }

    if (encontrados != quantidade_total)
    {
        return false;
    }

    for (size_t i = 0; i < quantidade_total; i++)
    {
        uint32_t indice = indices[i];
        disco->blocos[indice] = (Bloco){0};
        disco->bitmap[indice] = true;
        disco->donos_blocos[indice] = inode->id;
        disco->papeis_blocos[indice] = i == 0 ? papelIndice(inode) : TIPO_BLOCO_DADO;
        if (i > 0)
        {
            disco->blocos[indices[0]].tamanho[i - 1] = indice;
        }
    }

    inode->bloco_indice = indices[0];
    return true;
}

bool LiberarBlocos(Disco *disco, Inode *inode)
{
    size_t quantidade_dados = 0;

    if (!validarDisco(disco) || inode == NULL || (inode->tipo != ARQUIVO && inode->tipo != DIRETORIO) ||
        !validarBlocoIndice(disco, inode))
    {
        return false;
    }

    if (inode->tipo == ARQUIVO && !calcularQuantidadeBlocos(inode->tamanho, &quantidade_dados))
    {
        return false;
    }

    for (size_t i = 0; i < quantidade_dados; i++)
    {
        uint32_t indice = disco->blocos[inode->bloco_indice].tamanho[i];

        if (indice >= disco->quantidade_blocos || indice == inode->bloco_indice ||
            !disco->bitmap[indice] || disco->papeis_blocos[indice] != TIPO_BLOCO_DADO ||
            disco->donos_blocos[indice] != inode->id)
        {
            return false;
        }

        for (size_t j = 0; j < i; j++)
        {
            if (disco->blocos[inode->bloco_indice].tamanho[j] == indice)
            {
                return false;
            }
        }
    }

    for (size_t i = 0; i < quantidade_dados; i++)
    {
        uint32_t indice = disco->blocos[inode->bloco_indice].tamanho[i];
        liberarBlocoFisico(disco, indice);
    }

    liberarBlocoFisico(disco, inode->bloco_indice);
    inode->bloco_indice = BLOCO_NAO_ALOCADO;
    return true;
} 

bool redimensionarArquivo(Disco *disco, Inode *inode, size_t novo_tamanho)
{
    size_t quantidade_antiga;
    size_t quantidade_nova;
    uint32_t novos_indices[TAMANHO_DISCO];
    size_t novos_encontrados = 0;

    if (!validarDisco(disco) || inode == NULL || inode->tipo != ARQUIVO ||
        !validarBlocoIndice(disco, inode) ||
        !calcularQuantidadeBlocos(inode->tamanho, &quantidade_antiga) ||
        !calcularQuantidadeBlocos(novo_tamanho, &quantidade_nova) ||
        quantidade_nova >= sizeof(Bloco) / sizeof(uint32_t))
    {
        return false;
    }

    for (size_t i = 0; i < quantidade_antiga; i++)
    {
        uint32_t indice = disco->blocos[inode->bloco_indice].tamanho[i];
        if (indice >= disco->quantidade_blocos || indice == inode->bloco_indice ||
            !disco->bitmap[indice] || disco->papeis_blocos[indice] != TIPO_BLOCO_DADO ||
            disco->donos_blocos[indice] != inode->id)
        {
            return false;
        }
        for (size_t j = 0; j < i; j++)
        {
            if (disco->blocos[inode->bloco_indice].tamanho[j] == indice)
            {
                return false;
            }
        }
    }

    if (quantidade_nova > quantidade_antiga)
    {
        size_t adicionais = quantidade_nova - quantidade_antiga;
        for (size_t i = 0; i < disco->quantidade_blocos && novos_encontrados < adicionais; i++)
        {
            if (!disco->bitmap[i])
            {
                novos_indices[novos_encontrados++] = (uint32_t)i;
            }
        }
        if (novos_encontrados != adicionais)
        {
            return false;
        }
    }

    if (novo_tamanho > inode->tamanho)
    {
        size_t posicao = inode->tamanho;
        size_t restantes = novo_tamanho - inode->tamanho;
        while (restantes > 0)
        {
            size_t indice_dado = posicao / sizeof(Bloco);
            size_t deslocamento = posicao % sizeof(Bloco);
            size_t trecho = sizeof(Bloco) - deslocamento;
            if (trecho > restantes)
            {
                trecho = restantes;
            }
            if (indice_dado < quantidade_antiga)
            {
                uint32_t bloco = disco->blocos[inode->bloco_indice].tamanho[indice_dado];
                memset((unsigned char *)&disco->blocos[bloco] + deslocamento, 0, trecho);
            }
            posicao += trecho;
            restantes -= trecho;
        }
    }

    for (size_t i = quantidade_antiga; i < quantidade_nova; i++)
    {
        uint32_t indice = novos_indices[i - quantidade_antiga];
        disco->blocos[indice] = (Bloco){0};
        disco->bitmap[indice] = true;
        disco->papeis_blocos[indice] = TIPO_BLOCO_DADO;
        disco->donos_blocos[indice] = inode->id;
        disco->blocos[inode->bloco_indice].tamanho[i] = indice;
    }

    if (novo_tamanho < inode->tamanho && quantidade_nova > 0 && novo_tamanho % sizeof(Bloco) != 0)
    {
        uint32_t ultimo = disco->blocos[inode->bloco_indice].tamanho[quantidade_nova - 1];
        size_t deslocamento = novo_tamanho % sizeof(Bloco);
        memset((unsigned char *)&disco->blocos[ultimo] + deslocamento, 0, sizeof(Bloco) - deslocamento);
    }

    for (size_t i = quantidade_nova; i < quantidade_antiga; i++)
    {
        uint32_t indice = disco->blocos[inode->bloco_indice].tamanho[i];
        liberarBlocoFisico(disco, indice);
        disco->blocos[inode->bloco_indice].tamanho[i] = 0;
    }

    inode->tamanho = novo_tamanho;
    return true;
}