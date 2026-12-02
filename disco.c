#include "disco.h"
#include <stdlib.h>
#include <stdio.h>

void inicializar_disco(Disco *d, int disco_mb, int bloque_kb, MecanismoAsignacion mec, int min_kb, int max_kb) {
    d->disco_mb = disco_mb;
    d->bloque_kb = bloque_kb;
    d->total_bloques = (disco_mb * 1024) / bloque_kb;
    d->mecanismo = mec;
    d->min_archivo_kb = min_kb;
    d->max_archivo_kb = max_kb;

    d->bloques = malloc(sizeof(Bloque) * d->total_bloques);
    if (!d->bloques) {
        perror("Error asignando memoria para los bloques del disco");
        exit(EXIT_FAILURE);
    }

    for (int i = 0; i < d->total_bloques; i++) {
        d->bloques[i].id_bloque = i;
        d->bloques[i].ocupado = false;
        d->bloques[i].id_archivo = -1;
        d->bloques[i].siguiente_bloque = -1;
    }

    pthread_mutex_init(&d->mutex_disco, NULL);
}

void liberar_disco(Disco *d) {
    pthread_mutex_destroy(&d->mutex_disco);
    free(d->bloques);
}