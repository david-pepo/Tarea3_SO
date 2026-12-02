#ifndef DISCO_H
#define DISCO_H

#include <pthread.h>
#include <stdbool.h>

typedef enum {
    CONTIGUA = 1,
    ENLAZADA = 2,
    INDEXADA = 3
} MecanismoAsignacion;

typedef struct {
    int id_bloque;
    bool ocupado;
    int id_archivo;
    int siguiente_bloque;
} Bloque;

typedef struct {
    int disco_mb;
    int bloque_kb;
    int total_bloques;
    MecanismoAsignacion mecanismo;
    int min_archivo_kb;
    int max_archivo_kb;
    Bloque *bloques;
    pthread_mutex_t mutex_disco;
} Disco;

void inicializar_disco(Disco *d, int disco_mb, int bloque_kb, MecanismoAsignacion mec, int min_kb, int max_kb);
void liberar_disco(Disco *d);

#endif