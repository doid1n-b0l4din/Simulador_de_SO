#include "Arvore/inode.h"
#include <stdio.h>

static_assert(sizeof(Inode) <= sizeof(Bloco), "Inode nao cabe em um bloco");
static_assert(offsetof(Disco, blocos) % 8 == 0, "Blocos desalinhados para Inode");

void main()
{
    printf("%zu\n", sizeof(enum tipoInode));
    printf("%zu\n", sizeof(size_t));
    printf("%zu\n", offsetof(Disco, blocos));
}