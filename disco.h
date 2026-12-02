#ifndef DISCO_H
#define DISCO_H

#include <pthread.h>
#include <stdbool.h>

#define TAMANO_PUNTERO_BYTES 4

typedef enum {
    CONTIGUA = 1,
    ENLAZADA = 2,
    INDEXADA = 3
} MecanismoAsignacion;

typedef struct {
    int id_bloque;
    bool ocupado;
    bool es_indice;
    int id_archivo;
    int siguiente_bloque;
} Bloque;

typedef struct {
    int id_archivo;
    int tamano_kb;
    int bloques_datos;
    int bloques_totales;
    int bloque_inicio;
    int bloque_indice;
    int *tabla_indice;
    bool activo;
} Archivo;

typedef struct {
    bool exito;
    int id_archivo;
    int tamano_archivo_kb;
    long long posicion_logica_bytes;
    int bloque_logico;
    int bloque_fisico;
    int accesos_disco;
} ResultadoAcceso;

typedef struct {
    int disco_mb;
    int bloque_kb;
    int total_bloques;
    int bloques_libres;
    MecanismoAsignacion mecanismo;
    int min_archivo_kb;
    int max_archivo_kb;

    Bloque *bloques;
    Archivo *archivos;
    int num_archivos;
    int capacidad_archivos;
    int siguiente_id_archivo;

    int archivos_creados;
    int archivos_eliminados;
    int archivos_activos;

    long long total_operaciones_acceso;
    long long total_accesos_disco;

    bool simulacion_activa;
    pthread_mutex_t mutex_disco;
} Disco;

void inicializar_disco(Disco *d, int disco_mb, int bloque_kb, MecanismoAsignacion mec, int min_kb, int max_kb);
void liberar_disco(Disco *d);

int crear_archivo(Disco *d, int tamano_kb);
bool eliminar_archivo(Disco *d, int id_archivo);
int obtener_archivo_aleatorio(const Disco *d, unsigned int *seed);
int obtener_tamano_archivo(const Disco *d, int id_archivo);
ResultadoAcceso acceder_posicion_logica(Disco *d, int id_archivo, long long pos_logica_bytes);
double calcular_fragmentacion_externa(const Disco *d);
void imprimir_estado_archivo(const Disco *d, int id_archivo);
void imprimir_estadisticas_finales(const Disco *d);

#endif