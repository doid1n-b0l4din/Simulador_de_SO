#include "inode.h"
#include "sistema_arquivos.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

Inode criarInode(enum tipoInode tipo, size_t tamanho)
{
	Inode novo_inode = {0};
	novo_inode.tamanho = tamanho;
	novo_inode.tipo = tipo;
	novo_inode.id = BLOCO_NAO_ALOCADO;
	novo_inode.bloco_indice = BLOCO_NAO_ALOCADO;
	return novo_inode;
}

static bool nomeValido(const char *nome)
{
	return nome != NULL && nome[0] != '\0' && strcmp(nome, ".") != 0 && strcmp(nome, "..") != 0 &&
		strchr(nome, '/') == NULL && strlen(nome) < TAMANHO_MAX_NOME;
}

static Entrada *procurarFilho(const Entrada *diretorio, const char *nome)
{
	for (Entrada *filho = diretorio->primeiro_filho; filho != NULL; filho = filho->proximo_irmao)
	{
		if (strcmp(filho->nome, nome) == 0)
		{
			return filho;
		}
	}
	return NULL;
}

bool inicializarSistemaArquivos(SistemaArquivos *sistema, Disco *disco)
{
	if (sistema == NULL || disco == NULL || disco->quantidade_blocos == 0 ||
		disco->quantidade_blocos > TAMANHO_DISCO)
	{
		return false;
	}

	sistema->disco = disco;
	sistema->raiz = NULL;
	sistema->diretorio_atual = NULL;
	sistema->proximo_id = 1;

	Entrada *raiz = calloc(1, sizeof(*raiz));
	if (raiz == NULL)
	{
		return false;
	}

	strcpy(raiz->nome, "/");
	raiz->id = 0;
	raiz->inode = criarInode(DIRETORIO, 0);
	raiz->inode.id = raiz->id;
	if (!reservarBlocosLivres(disco, &raiz->inode))
	{
		free(raiz);
		return false;
	}

	sistema->raiz = raiz;
	sistema->diretorio_atual = raiz;
	return true;
}

static void destruirEntrada(SistemaArquivos *sistema, Entrada *entrada)
{
	Entrada *filho = entrada->primeiro_filho;
	while (filho != NULL)
	{
		Entrada *proximo = filho->proximo_irmao;
		destruirEntrada(sistema, filho);
		filho = proximo;
	}
	LiberarBlocos(sistema->disco, &entrada->inode);
	free(entrada);
}

void destruirSistemaArquivos(SistemaArquivos *sistema)
{
	if (sistema != NULL && sistema->raiz != NULL)
	{
		destruirEntrada(sistema, sistema->raiz);
		sistema->raiz = NULL;
		sistema->diretorio_atual = NULL;
		sistema->disco = NULL;
	}
}

Entrada *resolverCaminho(SistemaArquivos *sistema, const char *caminho)
{
	char copia[TAMANHO_MAX_CAMINHO];
	Entrada *atual;

	if (sistema == NULL || sistema->raiz == NULL || caminho == NULL ||
		strlen(caminho) >= sizeof(copia))
	{
		return NULL;
	}

	strcpy(copia, caminho);
	atual = caminho[0] == '/' ? sistema->raiz : sistema->diretorio_atual;

	for (char *parte = strtok(copia, "/"); parte != NULL; parte = strtok(NULL, "/"))
	{
		if (strcmp(parte, ".") == 0)
		{
			continue;
		}
		if (strcmp(parte, "..") == 0)
		{
			if (atual->pai != NULL)
			{
				atual = atual->pai;
			}
			continue;
		}
		if (atual->inode.tipo != DIRETORIO)
		{
			return NULL;
		}
		atual = procurarFilho(atual, parte);
		if (atual == NULL)
		{
			return NULL;
		}
	}

	return atual;
}

static bool separarPaiNome(SistemaArquivos *sistema, const char *caminho, Entrada **pai, char *nome)
{
	char copia[TAMANHO_MAX_CAMINHO];
	char *barra;
	size_t tamanho;

	if (caminho == NULL || strlen(caminho) >= sizeof(copia))
	{
		return false;
	}
	strcpy(copia, caminho);
	tamanho = strlen(copia);
	while (tamanho > 1 && copia[tamanho - 1] == '/')
	{
		copia[--tamanho] = '\0';
	}

	barra = strrchr(copia, '/');
	if (barra == NULL)
	{
		if (!nomeValido(copia))
		{
			return false;
		}
		strcpy(nome, copia);
		*pai = sistema->diretorio_atual;
	}
	else
	{
		char *ultimo_componente = barra + 1;
		if (!nomeValido(ultimo_componente))
		{
			return false;
		}
		strcpy(nome, ultimo_componente);
		if (barra == copia)
		{
			barra[1] = '\0';
		}
		else
		{
			*barra = '\0';
		}
		*pai = resolverCaminho(sistema, copia);
	}

	return *pai != NULL && (*pai)->inode.tipo == DIRETORIO;
}

static bool criarEntrada(SistemaArquivos *sistema, const char *caminho, enum tipoInode tipo, size_t tamanho)
{
	Entrada *pai;
	Entrada *nova;
	char nome[TAMANHO_MAX_NOME];

	if (sistema == NULL || sistema->proximo_id == BLOCO_NAO_ALOCADO ||
		!separarPaiNome(sistema, caminho, &pai, nome) || procurarFilho(pai, nome) != NULL)
	{
		return false;
	}

	nova = calloc(1, sizeof(*nova));
	if (nova == NULL)
	{
		return false;
	}

	strcpy(nova->nome, nome);
	nova->id = sistema->proximo_id;
	nova->inode = criarInode(tipo, tamanho);
	nova->inode.id = nova->id;
	nova->pai = pai;
	if (!reservarBlocosLivres(sistema->disco, &nova->inode))
	{
		free(nova);
		return false;
	}

	sistema->proximo_id++;
	if (pai->primeiro_filho == NULL)
	{
		pai->primeiro_filho = nova;
	}
	else
	{
		Entrada *ultimo = pai->primeiro_filho;
		while (ultimo->proximo_irmao != NULL)
		{
			ultimo = ultimo->proximo_irmao;
		}
		ultimo->proximo_irmao = nova;
	}
	return true;
}

bool criarDiretorio(SistemaArquivos *sistema, const char *caminho)
{
	return criarEntrada(sistema, caminho, DIRETORIO, 0);
}

bool criarArquivo(SistemaArquivos *sistema, const char *caminho, size_t tamanho)
{
	return criarEntrada(sistema, caminho, ARQUIVO, tamanho);
}

bool lerArquivo(SistemaArquivos *sistema, const char *caminho, unsigned char **dados, size_t *tamanho)
{
	Entrada *entrada = resolverCaminho(sistema, caminho);
	unsigned char *conteudo;
	size_t copiados = 0;
	size_t quantidade_blocos;
	uint32_t blocos[TAMANHO_DISCO];

	if (entrada == NULL || entrada->inode.tipo != ARQUIVO || dados == NULL || tamanho == NULL)
	{
		return false;
	}
	conteudo = malloc(entrada->inode.tamanho == 0 ? 1 : entrada->inode.tamanho);
	if (conteudo == NULL)
	{
		return false;
	}

	quantidade_blocos = entrada->inode.tamanho / sizeof(Bloco) +
		(entrada->inode.tamanho % sizeof(Bloco) != 0);
	for (size_t i = 0; i < quantidade_blocos; i++)
	{
		blocos[i] = sistema->disco->blocos[entrada->inode.bloco_indice].tamanho[i];
	}
	if (!processarOperacoesIO(sistema->disco, blocos, quantidade_blocos, false))
	{
		free(conteudo);
		return false;
	}
	for (size_t i = 0; i < quantidade_blocos; i++)
	{
		uint32_t indice = blocos[i];
		size_t trecho = entrada->inode.tamanho - copiados;
		if (trecho > sizeof(Bloco))
		{
			trecho = sizeof(Bloco);
		}
		memcpy(conteudo + copiados, &sistema->disco->blocos[indice], trecho);
		copiados += trecho;
	}

	*dados = conteudo;
	*tamanho = entrada->inode.tamanho;
	return true;
}

bool escreverArquivo(SistemaArquivos *sistema, const char *caminho, const unsigned char *dados, size_t tamanho)
{
	Entrada *entrada = resolverCaminho(sistema, caminho);
	size_t quantidade_blocos;
	size_t copiados = 0;
	uint32_t blocos[TAMANHO_DISCO];

	if (entrada == NULL || entrada->inode.tipo != ARQUIVO || (dados == NULL && tamanho != 0) ||
		!redimensionarArquivo(sistema->disco, &entrada->inode, tamanho))
	{
		return false;
	}

	quantidade_blocos = tamanho / sizeof(Bloco) + (tamanho % sizeof(Bloco) != 0);
	for (size_t i = 0; i < quantidade_blocos; i++)
	{
		blocos[i] = sistema->disco->blocos[entrada->inode.bloco_indice].tamanho[i];
	}
	if (!processarOperacoesIO(sistema->disco, blocos, quantidade_blocos, true))
	{
		return false;
	}
	for (size_t i = 0; i < quantidade_blocos; i++)
	{
		uint32_t indice = blocos[i];
		size_t trecho = tamanho - copiados;
		if (trecho > sizeof(Bloco))
		{
			trecho = sizeof(Bloco);
		}
		memset(&sistema->disco->blocos[indice], 0, sizeof(Bloco));
		memcpy(&sistema->disco->blocos[indice], dados + copiados, trecho);
		copiados += trecho;
	}
	return true;
}

bool redimensionarCaminho(SistemaArquivos *sistema, const char *caminho, size_t novo_tamanho)
{
	Entrada *entrada = resolverCaminho(sistema, caminho);
	return entrada != NULL && entrada->inode.tipo == ARQUIVO &&
		redimensionarArquivo(sistema->disco, &entrada->inode, novo_tamanho);
}

static bool removerEntradaDaArvore(SistemaArquivos *sistema, Entrada *entrada)
{
	Entrada *pai = entrada->pai;
	Entrada **cursor = &pai->primeiro_filho;
	while (*cursor != NULL && *cursor != entrada)
	{
		cursor = &(*cursor)->proximo_irmao;
	}
	if (*cursor == NULL || !LiberarBlocos(sistema->disco, &entrada->inode))
	{
		return false;
	}
	*cursor = entrada->proximo_irmao;
	if (sistema->diretorio_atual == entrada)
	{
		sistema->diretorio_atual = pai;
	}
	free(entrada);
	return true;
}

bool removerArquivo(SistemaArquivos *sistema, const char *caminho)
{
	Entrada *entrada = resolverCaminho(sistema, caminho);
	return entrada != NULL && entrada != sistema->raiz && entrada->inode.tipo == ARQUIVO &&
		removerEntradaDaArvore(sistema, entrada);
}

bool removerDiretorio(SistemaArquivos *sistema, const char *caminho)
{
	Entrada *entrada = resolverCaminho(sistema, caminho);
	return entrada != NULL && entrada != sistema->raiz && entrada->inode.tipo == DIRETORIO &&
		entrada->primeiro_filho == NULL && removerEntradaDaArvore(sistema, entrada);
}

bool mudarDiretorio(SistemaArquivos *sistema, const char *caminho)
{
	Entrada *entrada = resolverCaminho(sistema, caminho);
	if (entrada == NULL || entrada->inode.tipo != DIRETORIO)
	{
		return false;
	}
	sistema->diretorio_atual = entrada;
	return true;
}

void imprimirArvore(const Entrada *entrada, size_t profundidade)
{
	if (entrada == NULL)
	{
		return;
	}
	for (size_t i = 0; i < profundidade; i++)
	{
		printf("|   ");
	}
	if (profundidade > 0)
	{
		printf("|-- ");
	}
	if (entrada->pai == NULL)
	{
		puts("/ [DIR]");
	}
	else if (entrada->inode.tipo == DIRETORIO)
	{
		printf("%s/ [DIR]\n", entrada->nome);
	}
	else
	{
		printf("%s (%zu bytes) [ARQ]\n", entrada->nome, entrada->inode.tamanho);
	}
	for (const Entrada *filho = entrada->primeiro_filho; filho != NULL; filho = filho->proximo_irmao)
	{
		imprimirArvore(filho, profundidade + 1);
	}
}

static bool montarCaminho(const Entrada *entrada, char *destino, size_t capacidade)
{
	if (entrada->pai == NULL)
	{
		return snprintf(destino, capacidade, "/") < (int)capacidade;
	}
	if (!montarCaminho(entrada->pai, destino, capacidade))
	{
		return false;
	}
	size_t tamanho = strlen(destino);
	const char *separador = tamanho == 1 ? "" : "/";
	return snprintf(destino + tamanho, capacidade - tamanho, "%s%s", separador, entrada->nome) <
		(int)(capacidade - tamanho);
}

void imprimirCaminhoAtual(const SistemaArquivos *sistema)
{
	char caminho[TAMANHO_MAX_CAMINHO];
	if (sistema != NULL && sistema->diretorio_atual != NULL &&
		montarCaminho(sistema->diretorio_atual, caminho, sizeof(caminho)))
	{
		puts(caminho);
	}
}

static Entrada *procurarId(const Entrada *entrada, uint32_t id)
{
	if (entrada->id == id)
	{
		return (Entrada *)entrada;
	}
	for (Entrada *filho = entrada->primeiro_filho; filho != NULL; filho = filho->proximo_irmao)
	{
		Entrada *encontrado = procurarId(filho, id);
		if (encontrado != NULL)
		{
			return encontrado;
		}
	}
	return NULL;
}

static size_t bytesUsadosNoBloco(const SistemaArquivos *sistema, const Entrada *arquivo, uint32_t bloco)
{
	size_t quantidade = arquivo->inode.tamanho / sizeof(Bloco) +
		(arquivo->inode.tamanho % sizeof(Bloco) != 0);
	size_t restantes = arquivo->inode.tamanho;

	for (size_t i = 0; i < quantidade; i++)
	{
		uint32_t indice = sistema->disco->blocos[arquivo->inode.bloco_indice].tamanho[i];
		size_t usados = restantes > sizeof(Bloco) ? sizeof(Bloco) : restantes;
		if (indice == bloco)
		{
			return usados;
		}
		restantes -= usados;
	}
	return 0;
}

static void imprimirRelatorioArquivos(const SistemaArquivos *sistema, const Entrada *entrada)
{
	for (const Entrada *atual = entrada; atual != NULL; atual = atual->proximo_irmao)
	{
		if (atual->inode.tipo == ARQUIVO)
		{
			size_t quantidade = atual->inode.tamanho / sizeof(Bloco) +
				(atual->inode.tamanho % sizeof(Bloco) != 0);
			size_t alocado = quantidade * sizeof(Bloco);
			size_t blocos_fisicos = quantidade + 1;
			char caminho[TAMANHO_MAX_CAMINHO];
			if (montarCaminho(atual, caminho, sizeof(caminho)))
			{
				printf("Arquivo '%s': %zu bytes; bloco de indice %zu; dados alocados: %zu bytes (%zu blocos); ocupacao fisica: %zu bytes (%zu blocos); fragmentacao interna: %zu bytes\n",
					caminho, atual->inode.tamanho, (size_t)atual->inode.bloco_indice, alocado,
					quantidade, blocos_fisicos * sizeof(Bloco), blocos_fisicos,
					alocado - atual->inode.tamanho);
			}
		}
		imprimirRelatorioArquivos(sistema, atual->primeiro_filho);
	}
}

void imprimirStatus(const SistemaArquivos *sistema, bool detalhes)
{
	size_t ocupados = 0;
	size_t blocos_dados = 0;
	size_t dados_alocados = 0;
	size_t bytes_reais = 0;

	if (sistema == NULL || sistema->disco == NULL)
	{
		return;
	}

	for (size_t i = 0; i < sistema->disco->quantidade_blocos; i++)
	{
		if (sistema->disco->bitmap[i])
		{
			ocupados++;
		}
		if (sistema->disco->papeis_blocos[i] == TIPO_BLOCO_DADO)
		{
			blocos_dados++;
			dados_alocados += sizeof(Bloco);
			Entrada *dono = procurarId(sistema->raiz, sistema->disco->donos_blocos[i]);
			if (dono != NULL && dono->inode.tipo == ARQUIVO)
			{
				bytes_reais += bytesUsadosNoBloco(sistema, dono, (uint32_t)i);
			}
		}
	}

	printf("Tamanho do bloco: %zu bytes | Total de blocos: %zu (%zu bytes)\n",
		sizeof(Bloco), sistema->disco->quantidade_blocos,
		sizeof(Bloco) * sistema->disco->quantidade_blocos);
	printf("Blocos ocupados: %zu | Livres: %zu\n", ocupados, sistema->disco->quantidade_blocos - ocupados);
	printf("Dados dos arquivos: %zu bytes reais em %zu bytes alocados\n", bytes_reais, dados_alocados);

	if (detalhes)
	{
		puts("\n[MAPA DE ALOCACAO DO DISCO (INDEXADA)]");
		for (size_t i = 0; i < sistema->disco->quantidade_blocos; i++)
		{
			const char *nome_papel = "LIVRE";
			if (sistema->disco->papeis_blocos[i] == TIPO_BLOCO_INODE)
			{
				nome_papel = "INODE_DIR";
			}
			else if (sistema->disco->papeis_blocos[i] == TIPO_BLOCO_INDICE)
			{
				nome_papel = "INODE_INDICE";
			}
			else if (sistema->disco->papeis_blocos[i] == TIPO_BLOCO_DADO)
			{
				nome_papel = "DADO";
			}

			printf("Bloco %02zu [%s]", i, nome_papel);
			if (sistema->disco->bitmap[i])
			{
				Entrada *dono = procurarId(sistema->raiz, sistema->disco->donos_blocos[i]);
				char caminho[TAMANHO_MAX_CAMINHO];
				if (dono != NULL && montarCaminho(dono, caminho, sizeof(caminho)))
				{
					printf(" : '%s'", caminho);
					if (sistema->disco->papeis_blocos[i] == TIPO_BLOCO_DADO)
					{
						size_t usados = bytesUsadosNoBloco(sistema, dono, (uint32_t)i);
						printf(" (bloco de dados, %zu bytes usados)", usados);
					}
				}
			}
			putchar('\n');
		}

		puts("\n--- RELATORIO DE FRAGMENTACAO ---");
		imprimirRelatorioArquivos(sistema, sistema->raiz);
		puts("Fragmentacao externa: N/A (alocacao indexada aceita blocos dispersos)");
		puts("Necessidade de compactacao: NAO (alocacao indexada)");
		printf("Blocos de dados: %zu | Fragmentacao interna total: %zu bytes\n",
			blocos_dados, dados_alocados - bytes_reais);
	}
}