#include "disco.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

_Static_assert(sizeof(Bloco) == TAMANHO_BLOCO, "O tamanho dos blocos deve ser 4 KiB");

static size_t trilhaDoBloco(uint32_t bloco)
{
    return (size_t)bloco * NUMERO_TRILHAS / TAMANHO_DISCO;
}

static bool algoritmoValido(AlgoritmoEscalonamento algoritmo)
{
    return algoritmo >= ESCALONAMENTO_FCFS && algoritmo <= ESCALONAMENTO_CSCAN;
}

const char *nomeAlgoritmoDisco(AlgoritmoEscalonamento algoritmo)
{
    switch (algoritmo)
    {
        case ESCALONAMENTO_FCFS: return "FCFS";
        case ESCALONAMENTO_SSTF: return "SSTF";
        case ESCALONAMENTO_SCAN: return "SCAN";
        case ESCALONAMENTO_CSCAN: return "C-SCAN";
        default: return "DESCONHECIDO";
    }
}

bool configurarEscalonamento(Disco *disco, AlgoritmoEscalonamento algoritmo)
{
    if (disco == NULL || !algoritmoValido(algoritmo))
    {
        return false;
    }
    disco->algoritmo = algoritmo;
    return true;
}

static size_t escolherRequisicao(const size_t *trilhas, const bool *atendidas,
    size_t quantidade, size_t atual, int direcao)
{
    size_t escolhida = quantidade;
    size_t menor_distancia = SIZE_MAX;

    for (size_t i = 0; i < quantidade; i++)
    {
        if (atendidas[i] || (direcao > 0 && trilhas[i] < atual) ||
            (direcao < 0 && trilhas[i] > atual))
        {
            continue;
        }
        size_t distancia = trilhas[i] > atual ? trilhas[i] - atual : atual - trilhas[i];
        if (distancia < menor_distancia)
        {
            menor_distancia = distancia;
            escolhida = i;
        }
    }
    return escolhida;
}

static bool existeRequisicao(const bool *atendidas, size_t quantidade)
{
    for (size_t i = 0; i < quantidade; i++)
    {
        if (!atendidas[i])
        {
            return true;
        }
    }
    return false;
}

static void imprimirRota(const size_t *rota, size_t quantidade, uint64_t *movimento)
{
    *movimento = 0;
    for (size_t i = 0; i < quantidade; i++)
    {
        printf("%s%zu", i == 0 ? "" : " -> ", rota[i]);
        if (i > 0)
        {
            *movimento += rota[i] > rota[i - 1] ? rota[i] - rota[i - 1] : rota[i - 1] - rota[i];
        }
    }
    putchar('\n');
}

static bool escalonarRequisicoes(Disco *disco, const size_t *trilhas, size_t quantidade,
    size_t cabeca_inicial, uint64_t *movimento)
{
    bool atendidas[TAMANHO_DISCO] = {false};
    size_t rota[TAMANHO_DISCO + 3];
    size_t total_rota = 1;
    size_t atual = cabeca_inicial;

    rota[0] = cabeca_inicial;
    if (disco->algoritmo == ESCALONAMENTO_FCFS)
    {
        for (size_t i = 0; i < quantidade; i++)
        {
            rota[total_rota++] = trilhas[i];
        }
    }
    else if (disco->algoritmo == ESCALONAMENTO_SSTF)
    {
        while (existeRequisicao(atendidas, quantidade))
        {
            size_t indice = escolherRequisicao(trilhas, atendidas, quantidade, atual, 0);
            atendidas[indice] = true;
            atual = trilhas[indice];
            rota[total_rota++] = atual;
        }
    }
    else
    {
        int direcao = 1;
        while (existeRequisicao(atendidas, quantidade))
        {
            size_t indice = escolherRequisicao(trilhas, atendidas, quantidade, atual, direcao);
            if (indice == quantidade)
            {
                if (disco->algoritmo == ESCALONAMENTO_SCAN)
                {
                    atual = direcao > 0 ? NUMERO_TRILHAS - 1 : 0;
                    rota[total_rota++] = atual;
                    direcao = -direcao;
                }
                else
                {
                    if (direcao > 0)
                    {
                        rota[total_rota++] = NUMERO_TRILHAS - 1;
                        rota[total_rota++] = 0;
                        atual = 0;
                        direcao = 1;
                    }
                    else
                    {
                        rota[total_rota++] = 0;
                        rota[total_rota++] = NUMERO_TRILHAS - 1;
                        atual = NUMERO_TRILHAS - 1;
                        direcao = -1;
                    }
                }
                continue;
            }
            atendidas[indice] = true;
            atual = trilhas[indice];
            rota[total_rota++] = atual;
        }
    }

    printf("Ordem de atendimento: ");
    imprimirRota(rota, total_rota, movimento);
    printf("Movimento total do braco: %" PRIu64 " trilhas\n", *movimento);
    disco->cabeca_trilha = rota[total_rota - 1];
    disco->movimento_total += *movimento;
    return true;
}

static size_t escolherPaginaLivre(const Disco *disco)
{
    size_t escolhida = TAMANHO_DISCO;
    for (size_t i = 0; i < TAMANHO_DISCO; i++)
    {
        if (!disco->pagina_ssd_ocupada[i] &&
            (escolhida == TAMANHO_DISCO ||
                disco->ciclos_apagamento[i] < disco->ciclos_apagamento[escolhida]))
        {
            escolhida = i;
        }
    }
    return escolhida;
}

static bool traduzirPaginaSSD(Disco *disco, uint32_t bloco_logico, bool escrita, size_t *pagina_fisica)
{
    uint32_t antiga;
    size_t nova;

    if (bloco_logico >= TAMANHO_DISCO || pagina_fisica == NULL)
    {
        return false;
    }
    antiga = disco->pagina_logica_para_fisica[bloco_logico];
    if (escrita && antiga != UINT32_MAX)
    {
        nova = escolherPaginaLivre(disco);
        if (nova != TAMANHO_DISCO)
        {
            disco->pagina_ssd_ocupada[antiga] = false;
            disco->ciclos_apagamento[antiga]++;
            disco->pagina_ssd_ocupada[nova] = true;
            disco->pagina_logica_para_fisica[bloco_logico] = (uint32_t)nova;
            antiga = (uint32_t)nova;
        }
        else
        {
            disco->ciclos_apagamento[antiga]++;
        }
    }
    else if (antiga == UINT32_MAX)
    {
        nova = escolherPaginaLivre(disco);
        if (nova == TAMANHO_DISCO)
        {
            return false;
        }
        disco->pagina_ssd_ocupada[nova] = true;
        disco->pagina_logica_para_fisica[bloco_logico] = (uint32_t)nova;
        antiga = (uint32_t)nova;
    }
    *pagina_fisica = antiga;
    return true;
}

bool processarOperacoesIO(Disco *disco, const uint32_t *blocos, size_t quantidade, bool escrita)
{
    size_t trilhas[TAMANHO_DISCO];
    uint64_t movimento = 0;

    if (disco == NULL || (blocos == NULL && quantidade != 0) || quantidade > TAMANHO_DISCO ||
        !algoritmoValido(disco->algoritmo))
    {
        return false;
    }
    if (quantidade == 0)
    {
        return true;
    }

    printf("\n[E/S DE DISCO: %s]\n", escrita ? "GRAVACAO" : "LEITURA");
    printf("Fila de blocos solicitados:");
    for (size_t i = 0; i < quantidade; i++)
    {
        if (blocos[i] >= disco->quantidade_blocos)
        {
            return false;
        }
        trilhas[i] = trilhaDoBloco(blocos[i]);
        printf(" %sbloco %u (trilha %zu)", i == 0 ? "" : "| ", blocos[i], trilhas[i]);
    }
    putchar('\n');

    if (disco->ssd_ativo)
    {
        puts("SSD: traducao de paginas; sem movimento de braco.");
        for (size_t i = 0; i < quantidade; i++)
        {
            size_t pagina;
            if (!traduzirPaginaSSD(disco, blocos[i], escrita, &pagina))
            {
                fputs("Falha na traducao da pagina SSD: sem paginas fisicas livres.\n", stderr);
                return false;
            }
            printf("Pagina logica %u -> pagina fisica %zu%s\n",
                blocos[i], pagina, escrita ? " (wear leveling ativo)" : "");
        }
    }
    else
    {
        printf("--- ESCALONAMENTO: %s ---\n", nomeAlgoritmoDisco(disco->algoritmo));
        if (!escalonarRequisicoes(disco, trilhas, quantidade, disco->cabeca_trilha, &movimento))
        {
            return false;
        }
        printf("Deslocamento desta operacao: %" PRIu64 " trilhas\n", movimento);
    }
    disco->operacoes_io += quantidade;
    return true;
}

bool imprimirDemoEscalonamento(Disco *disco)
{
    const size_t trilhas[] = {98, 183, 37, 122, 14};
    uint64_t movimento;
    if (disco == NULL || !algoritmoValido(disco->algoritmo))
    {
        return false;
    }
    disco->cabeca_trilha = 53;
    printf("\n--- ESCALONAMENTO DE DISCO: %s ---\n", nomeAlgoritmoDisco(disco->algoritmo));
    puts("Fila de requisicoes nas trilhas: 98, 183, 37, 122, 14");
    puts("Posicao inicial da cabeca: trilha 53");
    return escalonarRequisicoes(disco, trilhas, sizeof(trilhas) / sizeof(trilhas[0]),
        disco->cabeca_trilha, &movimento);
}

bool configurarSSD(Disco *disco, bool ativo)
{
    if (disco == NULL)
    {
        return false;
    }
    disco->ssd_ativo = ativo;
    return true;
}

void liberarPaginaSSD(Disco *disco, uint32_t bloco_logico)
{
    if (disco == NULL || bloco_logico >= TAMANHO_DISCO)
    {
        return;
    }
    uint32_t pagina = disco->pagina_logica_para_fisica[bloco_logico];
    if (pagina != UINT32_MAX && pagina < TAMANHO_DISCO)
    {
        disco->pagina_ssd_ocupada[pagina] = false;
        disco->ciclos_apagamento[pagina]++;
        disco->pagina_logica_para_fisica[bloco_logico] = UINT32_MAX;
    }
}

bool inicializarRaid(ArranjoRaid *raid, NivelRaid nivel)
{
    if (raid == NULL || (nivel != RAID_0 && nivel != RAID_1 && nivel != RAID_5))
    {
        return false;
    }
    memset(raid, 0, sizeof(*raid));
    raid->nivel = nivel;
    return true;
}

static size_t capacidadeRaid(NivelRaid nivel)
{
    switch (nivel)
    {
        case RAID_0: return NUMERO_DISCOS_RAID * TAMANHO_BLOCO;
        case RAID_1: return TAMANHO_BLOCO;
        case RAID_5: return MAX_DADOS_RAID5;
        default: return 0;
    }
}

bool escreverRaid(ArranjoRaid *raid, const unsigned char *dados, size_t tamanho)
{
    if (raid == NULL || (dados == NULL && tamanho != 0) ||
        tamanho > capacidadeRaid(raid->nivel))
    {
        return false;
    }
    for (size_t i = 0; i < NUMERO_DISCOS_RAID; i++)
    {
        if (raid->discos_falhos[i])
        {
            return false;
        }
    }
    memset(raid->dados, 0, sizeof(raid->dados));
    if (tamanho == 0)
    {
        raid->tamanho = 0;
        return true;
    }

    if (raid->nivel == RAID_0)
    {
        size_t copiados = 0;
        for (size_t disco = 0; disco < NUMERO_DISCOS_RAID && copiados < tamanho; disco++)
        {
            size_t trecho = tamanho - copiados;
            if (trecho > TAMANHO_BLOCO)
            {
                trecho = TAMANHO_BLOCO;
            }
            memcpy(raid->dados[disco], dados + copiados, trecho);
            copiados += trecho;
        }
    }
    else if (raid->nivel == RAID_1)
    {
        for (size_t disco = 0; disco < NUMERO_DISCOS_RAID; disco++)
        {
            memcpy(raid->dados[disco], dados, tamanho);
        }
    }
    else
    {
        size_t primeiro = tamanho > TAMANHO_BLOCO ? TAMANHO_BLOCO : tamanho;
        size_t segundo = tamanho - primeiro;
        memcpy(raid->dados[0], dados, primeiro);
        memcpy(raid->dados[1], dados + primeiro, segundo);
        for (size_t i = 0; i < TAMANHO_BLOCO; i++)
        {
            raid->dados[2][i] = raid->dados[0][i] ^ raid->dados[1][i];
        }
    }
    raid->tamanho = tamanho;
    return true;
}

bool lerRaid(const ArranjoRaid *raid, unsigned char *dados, size_t capacidade, size_t *tamanho)
{
    unsigned char blocos[2][TAMANHO_BLOCO];
    size_t falhas = 0;
    size_t disco_falho = NUMERO_DISCOS_RAID;

    if (raid == NULL || dados == NULL || tamanho == NULL || capacidade < raid->tamanho)
    {
        return false;
    }
    for (size_t i = 0; i < NUMERO_DISCOS_RAID; i++)
    {
        if (raid->discos_falhos[i])
        {
            falhas++;
            disco_falho = i;
        }
    }

    if (raid->nivel == RAID_0)
    {
        if (falhas != 0)
        {
            return false;
        }
        size_t copiados = 0;
        for (size_t disco = 0; disco < NUMERO_DISCOS_RAID && copiados < raid->tamanho; disco++)
        {
            size_t trecho = raid->tamanho - copiados;
            if (trecho > TAMANHO_BLOCO)
            {
                trecho = TAMANHO_BLOCO;
            }
            memcpy(dados + copiados, raid->dados[disco], trecho);
            copiados += trecho;
        }
    }
    else if (raid->nivel == RAID_1)
    {
        if (falhas >= NUMERO_DISCOS_RAID)
        {
            return false;
        }
        size_t origem = 0;
        while (raid->discos_falhos[origem])
        {
            origem++;
        }
        memcpy(dados, raid->dados[origem], raid->tamanho);
    }
    else
    {
        if (falhas > 1)
        {
            return false;
        }
        memcpy(blocos[0], raid->dados[0], TAMANHO_BLOCO);
        memcpy(blocos[1], raid->dados[1], TAMANHO_BLOCO);
        if (falhas == 1 && disco_falho < 2)
        {
            size_t sobrevivente = 1 - disco_falho;
            for (size_t i = 0; i < TAMANHO_BLOCO; i++)
            {
                blocos[disco_falho][i] = raid->dados[sobrevivente][i] ^ raid->dados[2][i];
            }
        }
        size_t primeiro = raid->tamanho > TAMANHO_BLOCO ? TAMANHO_BLOCO : raid->tamanho;
        memcpy(dados, blocos[0], primeiro);
        if (raid->tamanho > primeiro)
        {
            memcpy(dados + primeiro, blocos[1], raid->tamanho - primeiro);
        }
    }
    *tamanho = raid->tamanho;
    return true;
}

bool definirFalhaRaid(ArranjoRaid *raid, size_t indice_disco, bool falhou)
{
    if (raid == NULL || indice_disco >= NUMERO_DISCOS_RAID)
    {
        return false;
    }
    raid->discos_falhos[indice_disco] = falhou;
    return true;
}

Bloco criarbloco() //Blocos são criados na stack
{
    Bloco novoBloco = {0}; 
    return novoBloco;
}

Disco *criarDisco() //Discos são criados no heap
{
    Disco *novoDisco = calloc(1, sizeof(Disco));
    if (novoDisco == NULL)
    {
        goto disco_null;
    }

    (*novoDisco).quantidade_blocos = TAMANHO_DISCO;
    (*novoDisco).algoritmo = ESCALONAMENTO_SSTF;
    (*novoDisco).cabeca_trilha = 0;
    for (size_t i = 0; i < TAMANHO_DISCO; i++)
    {
        (*novoDisco).pagina_logica_para_fisica[i] = UINT32_MAX;
    }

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