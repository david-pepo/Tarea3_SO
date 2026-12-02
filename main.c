#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <time.h>
#include <pthread.h>
#include "disco.h"

static bool simulacion_sigue_activa(Disco *d) {
    pthread_mutex_lock(&d->mutex_disco);
    bool activa = d->simulacion_activa;
    pthread_mutex_unlock(&d->mutex_disco);
    return activa;
}

static bool esperar_segundos(Disco *d, int segundos) {
    int ciclos = segundos * 10;
    struct timespec ts = {0, 100000000L};

    for (int i = 0; i < ciclos; i++) {
        if (!simulacion_sigue_activa(d)) {
            return false;
        }
        nanosleep(&ts, NULL);
    }
    return simulacion_sigue_activa(d);
}

static void* hilo_creacion(void *arg) {
    Disco *d = (Disco *)arg;
    unsigned int seed = (unsigned int)time(NULL) ^ (unsigned int)(uintptr_t)pthread_self() ^ 1U;
    int tiempo = 0;

    while (simulacion_sigue_activa(d)) {
        pthread_mutex_lock(&d->mutex_disco);
        if (!d->simulacion_activa) {
            pthread_mutex_unlock(&d->mutex_disco);
            break;
        }

        int rango = d->max_archivo_kb - d->min_archivo_kb + 1;
        int tamano_kb = d->min_archivo_kb + (int)(rand_r(&seed) % rango);
        int id = crear_archivo(d, tamano_kb);

        if (id == -1) {
            double frag = calcular_fragmentacion_externa(d);
            printf("\n[t=%02ds][FIN] No se pudo asignar Archivo de %d KB (Libres: %d/%d bloques | Frag. externa: %.2f%%).\n",
                   tiempo, tamano_kb, d->bloques_libres, d->total_bloques, frag);
            d->simulacion_activa = false;
            pthread_mutex_unlock(&d->mutex_disco);
            break;
        }

        double frag = calcular_fragmentacion_externa(d);
        printf("[t=%02ds][CREAR] Archivo #%d (%d KB) asignado | Libres: %d/%d | Frag. externa: %.2f%%\n",
               tiempo, id, tamano_kb, d->bloques_libres, d->total_bloques, frag);
        imprimir_estado_archivo(d, id);
        pthread_mutex_unlock(&d->mutex_disco);

        if (!esperar_segundos(d, 2)) break;
        tiempo += 2;
    }

    return NULL;
}

static void* hilo_eliminacion(void *arg) {
    Disco *d = (Disco *)arg;
    unsigned int seed = (unsigned int)time(NULL) ^ (unsigned int)(uintptr_t)pthread_self() ^ 2U;

    if (!esperar_segundos(d, 30)) return NULL;
    int tiempo = 30;

    while (simulacion_sigue_activa(d)) {
        pthread_mutex_lock(&d->mutex_disco);
        if (!d->simulacion_activa) {
            pthread_mutex_unlock(&d->mutex_disco);
            break;
        }

        int id = obtener_archivo_aleatorio(d, &seed);
        if (id != -1 && eliminar_archivo(d, id)) {
            double frag = calcular_fragmentacion_externa(d);
            printf("[t=%02ds][ELIMINAR] Archivo #%d eliminado | Libres: %d/%d | Frag. externa: %.2f%%\n",
                   tiempo, id, d->bloques_libres, d->total_bloques, frag);
        }
        pthread_mutex_unlock(&d->mutex_disco);

        if (!esperar_segundos(d, 5)) break;
        tiempo += 5;
    }

    return NULL;
}

static void* hilo_acceso(void *arg) {
    Disco *d = (Disco *)arg;
    unsigned int seed = (unsigned int)time(NULL) ^ (unsigned int)(uintptr_t)pthread_self() ^ 3U;

    if (!esperar_segundos(d, 30)) return NULL;
    int tiempo = 30;

    while (simulacion_sigue_activa(d)) {
        pthread_mutex_lock(&d->mutex_disco);
        if (!d->simulacion_activa) {
            pthread_mutex_unlock(&d->mutex_disco);
            break;
        }

        int id = obtener_archivo_aleatorio(d, &seed);
        if (id != -1) {
            int tam_kb = obtener_tamano_archivo(d, id);
            long long max_bytes = (long long)tam_kb * 1024;
            long long rnd = ((long long)rand_r(&seed) << 31) ^ (long long)rand_r(&seed);
            long long pos_logica = rnd % max_bytes;

            ResultadoAcceso acc = acceder_posicion_logica(d, id, pos_logica);
            if (acc.exito) {
                double frag = calcular_fragmentacion_externa(d);
                printf("[t=%02ds][ACCESO] Archivo #%d (%d KB) | Pos. logica: %lld B (Bloque logico %d) -> Bloque fisico: %d | Accesos: %d | Frag. externa: %.2f%%\n",
                       tiempo, acc.id_archivo, acc.tamano_archivo_kb, acc.posicion_logica_bytes,
                       acc.bloque_logico, acc.bloque_fisico, acc.accesos_disco, frag);
            }
        }
        pthread_mutex_unlock(&d->mutex_disco);

        if (!esperar_segundos(d, 5)) break;
        tiempo += 5;
    }

    return NULL;
}

int main(void) {
    int disco_mb, bloque_kb, opcion_mec, min_kb, max_kb;

    printf("=== Simulador de Gestion de Almacenamiento Secundario ===\n");

    do {
        printf("Ingrese tamano del disco (MB): ");
        if (scanf("%d", &disco_mb) != 1) return 1;
    } while (disco_mb <= 0);

    do {
        printf("Ingrese tamano de cada bloque (KB): ");
        if (scanf("%d", &bloque_kb) != 1) return 1;
    } while (bloque_kb <= 0 || bloque_kb > disco_mb * 1024);

    do {
        printf("Seleccione mecanismo (1: Contigua, 2: Enlazada, 3: Indexada): ");
        if (scanf("%d", &opcion_mec) != 1) return 1;
    } while (opcion_mec < 1 || opcion_mec > 3);

    do {
        printf("Ingrese tamano minimo de archivo (KB): ");
        if (scanf("%d", &min_kb) != 1) return 1;
    } while (min_kb <= 0);

    do {
        printf("Ingrese tamano maximo de archivo (KB): ");
        if (scanf("%d", &max_kb) != 1) return 1;
    } while (max_kb < min_kb);

    Disco disco;
    inicializar_disco(&disco, disco_mb, bloque_kb, (MecanismoAsignacion)opcion_mec, min_kb, max_kb);

    printf("\n[OK] Disco inicializado: %d MB divididos en %d bloques de %d KB.\n",
           disco.disco_mb, disco.total_bloques, disco.bloque_kb);
    printf("[INFO] Iniciando simulacion (creacion cada 2s; eliminacion y acceso cada 5s desde t=30s)...\n\n");

    pthread_t th_crear, th_eliminar, th_acceder;
    pthread_create(&th_crear, NULL, hilo_creacion, &disco);
    pthread_create(&th_eliminar, NULL, hilo_eliminacion, &disco);
    pthread_create(&th_acceder, NULL, hilo_acceso, &disco);

    pthread_join(th_crear, NULL);
    pthread_join(th_eliminar, NULL);
    pthread_join(th_acceder, NULL);

    imprimir_estadisticas_finales(&disco);
    liberar_disco(&disco);
    return 0;
}