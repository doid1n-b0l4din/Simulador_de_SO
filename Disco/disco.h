#ifndef DISCO_H
#define DISCO_H
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#define TAMANHO_DISCO 16 // 16 blocos de 4 KiB totalizam 64 KiB
#define TAMANHO_BLOCO 4096
#define NUMERO_TRILHAS 200
#define NUMERO_DISCOS_RAID 3
#define MAX_DADOS_RAID5 (2 * TAMANHO_BLOCO)

typedef enum algoritmo_escalonamento
{
    ESCALONAMENTO_FCFS,
    ESCALONAMENTO_SSTF,
    ESCALONAMENTO_SCAN,
    ESCALONAMENTO_CSCAN
} AlgoritmoEscalonamento;

typedef enum nivel_raid
{
    RAID_0,
    RAID_1,
    RAID_5
} NivelRaid;

typedef struct arranjo_raid
{
    NivelRaid nivel;
    bool discos_falhos[NUMERO_DISCOS_RAID];
    size_t tamanho;
    unsigned char dados[NUMERO_DISCOS_RAID][TAMANHO_BLOCO];
} ArranjoRaid;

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
    AlgoritmoEscalonamento algoritmo;
    size_t cabeca_trilha;
    uint64_t movimento_total;
    uint64_t operacoes_io;
    bool ssd_ativo;
    uint32_t pagina_logica_para_fisica[TAMANHO_DISCO];
    uint32_t ciclos_apagamento[TAMANHO_DISCO];
    bool pagina_ssd_ocupada[TAMANHO_DISCO];
}Disco;

Bloco criarbloco();
Disco *criarDisco();
const char *nomeAlgoritmoDisco(AlgoritmoEscalonamento algoritmo);
bool configurarEscalonamento(Disco *disco, AlgoritmoEscalonamento algoritmo);
bool processarOperacoesIO(Disco *disco, const uint32_t *blocos, size_t quantidade, bool escrita);
bool imprimirDemoEscalonamento(Disco *disco);
bool configurarSSD(Disco *disco, bool ativo);
void liberarPaginaSSD(Disco *disco, uint32_t bloco_logico);
bool inicializarRaid(ArranjoRaid *raid, NivelRaid nivel);
bool escreverRaid(ArranjoRaid *raid, const unsigned char *dados, size_t tamanho);
bool lerRaid(const ArranjoRaid *raid, unsigned char *dados, size_t capacidade, size_t *tamanho);
bool definirFalhaRaid(ArranjoRaid *raid, size_t indice_disco, bool falhou);
#endif