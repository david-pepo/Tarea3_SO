#define _POSIX_C_SOURCE 200809L
#include "disco.h"
#include <stdlib.h>
#include <stdio.h>

void inicializar_disco(Disco *d, int disco_mb, int bloque_kb, MecanismoAsignacion mec, int min_kb, int max_kb) {
    d->disco_mb = disco_mb;
    d->bloque_kb = bloque_kb;
    d->total_bloques = (disco_mb * 1024) / bloque_kb;
    d->bloques_libres = d->total_bloques;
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
        d->bloques[i].es_indice = false;
        d->bloques[i].id_archivo = -1;
        d->bloques[i].siguiente_bloque = -1;
    }

    d->capacidad_archivos = 64;
    d->num_archivos = 0;
    d->siguiente_id_archivo = 1;
    d->archivos = malloc(sizeof(Archivo) * d->capacidad_archivos);
    if (!d->archivos) {
        perror("Error asignando memoria para la tabla de archivos");
        free(d->bloques);
        exit(EXIT_FAILURE);
    }

    d->archivos_creados = 0;
    d->archivos_eliminados = 0;
    d->archivos_activos = 0;

    d->total_operaciones_acceso = 0;
    d->total_accesos_disco = 0;

    pthread_mutex_init(&d->mutex_disco, NULL);
    d->simulacion_activa = true;
}

void liberar_disco(Disco *d) {
    pthread_mutex_destroy(&d->mutex_disco);
    for (int i = 0; i < d->num_archivos; i++) {
        free(d->archivos[i].tabla_indice);
    }
    free(d->archivos);
    free(d->bloques);
}

static bool asignar_contigua(Disco *d, Archivo *arch) {
    int bloques_necesarios = (arch->tamano_kb + d->bloque_kb - 1) / d->bloque_kb;
    if (d->bloques_libres < bloques_necesarios) {
        return false;
    }

    int consecutivos = 0;
    int inicio = -1;

    for (int i = 0; i < d->total_bloques; i++) {
        if (!d->bloques[i].ocupado) {
            if (consecutivos == 0) inicio = i;
            consecutivos++;
            if (consecutivos == bloques_necesarios) {
                for (int j = inicio; j < inicio + bloques_necesarios; j++) {
                    d->bloques[j].ocupado = true;
                    d->bloques[j].es_indice = false;
                    d->bloques[j].id_archivo = arch->id_archivo;
                    d->bloques[j].siguiente_bloque = -1;
                }
                arch->bloques_datos = bloques_necesarios;
                arch->bloques_totales = bloques_necesarios;
                arch->bloque_inicio = inicio;
                arch->bloque_indice = -1;
                arch->tabla_indice = NULL;
                return true;
            }
        } else {
            consecutivos = 0;
            inicio = -1;
        }
    }

    return false;
}

static bool asignar_enlazada(Disco *d, Archivo *arch) {
    long long bytes_archivo = (long long)arch->tamano_kb * 1024;
    int bytes_utiles = (d->bloque_kb * 1024) - TAMANO_PUNTERO_BYTES;
    if (bytes_utiles <= 0) return false;

    int bloques_necesarios = (int)((bytes_archivo + bytes_utiles - 1) / bytes_utiles);
    if (d->bloques_libres < bloques_necesarios) {
        return false;
    }

    int asignados = 0;
    int anterior = -1;
    int primero = -1;

    for (int i = 0; i < d->total_bloques && asignados < bloques_necesarios; i++) {
        if (!d->bloques[i].ocupado) {
            d->bloques[i].ocupado = true;
            d->bloques[i].es_indice = false;
            d->bloques[i].id_archivo = arch->id_archivo;
            d->bloques[i].siguiente_bloque = -1;

            if (primero == -1) {
                primero = i;
            }
            if (anterior != -1) {
                d->bloques[anterior].siguiente_bloque = i;
            }
            anterior = i;
            asignados++;
        }
    }

    arch->bloques_datos = bloques_necesarios;
    arch->bloques_totales = bloques_necesarios;
    arch->bloque_inicio = primero;
    arch->bloque_indice = -1;
    arch->tabla_indice = NULL;
    return true;
}

static bool asignar_indexada(Disco *d, Archivo *arch) {
    int bloques_datos = (arch->tamano_kb + d->bloque_kb - 1) / d->bloque_kb;
    int max_punteros = (d->bloque_kb * 1024) / TAMANO_PUNTERO_BYTES;

    if (bloques_datos > max_punteros) {
        return false;
    }

    int bloques_totales = bloques_datos + 1;
    if (d->bloques_libres < bloques_totales) {
        return false;
    }

    int *tabla = malloc(sizeof(int) * bloques_datos);
    if (!tabla) return false;

    int bloque_idx = -1;
    int asignados = 0;

    for (int i = 0; i < d->total_bloques && (bloque_idx == -1 || asignados < bloques_datos); i++) {
        if (!d->bloques[i].ocupado) {
            d->bloques[i].ocupado = true;
            d->bloques[i].id_archivo = arch->id_archivo;
            d->bloques[i].siguiente_bloque = -1;

            if (bloque_idx == -1) {
                bloque_idx = i;
                d->bloques[i].es_indice = true;
            } else {
                d->bloques[i].es_indice = false;
                tabla[asignados++] = i;
            }
        }
    }

    arch->bloques_datos = bloques_datos;
    arch->bloques_totales = bloques_totales;
    arch->bloque_inicio = tabla[0];
    arch->bloque_indice = bloque_idx;
    arch->tabla_indice = tabla;
    return true;
}

int crear_archivo(Disco *d, int tamano_kb) {
    if (d->num_archivos == d->capacidad_archivos) {
        int nueva_cap = d->capacidad_archivos * 2;
        Archivo *tmp = realloc(d->archivos, sizeof(Archivo) * nueva_cap);
        if (!tmp) return -1;
        d->archivos = tmp;
        d->capacidad_archivos = nueva_cap;
    }

    Archivo nuevo;
    nuevo.id_archivo = d->siguiente_id_archivo;
    nuevo.tamano_kb = tamano_kb;
    nuevo.bloques_datos = 0;
    nuevo.bloques_totales = 0;
    nuevo.bloque_inicio = -1;
    nuevo.bloque_indice = -1;
    nuevo.tabla_indice = NULL;
    nuevo.activo = true;

    bool ok = false;
    if (d->mecanismo == CONTIGUA) {
        ok = asignar_contigua(d, &nuevo);
    } else if (d->mecanismo == ENLAZADA) {
        ok = asignar_enlazada(d, &nuevo);
    } else if (d->mecanismo == INDEXADA) {
        ok = asignar_indexada(d, &nuevo);
    }

    if (!ok) {
        return -1;
    }

    d->archivos[d->num_archivos++] = nuevo;
    d->siguiente_id_archivo++;
    d->bloques_libres -= nuevo.bloques_totales;
    d->archivos_creados++;
    d->archivos_activos++;

    return nuevo.id_archivo;
}

bool eliminar_archivo(Disco *d, int id_archivo) {
    Archivo *arch = NULL;
    for (int i = 0; i < d->num_archivos; i++) {
        if (d->archivos[i].activo && d->archivos[i].id_archivo == id_archivo) {
            arch = &d->archivos[i];
            break;
        }
    }
    if (!arch) return false;

    if (d->mecanismo == CONTIGUA) {
        for (int i = arch->bloque_inicio; i < arch->bloque_inicio + arch->bloques_totales; i++) {
            d->bloques[i].ocupado = false;
            d->bloques[i].id_archivo = -1;
            d->bloques[i].siguiente_bloque = -1;
        }
    } else if (d->mecanismo == ENLAZADA) {
        int actual = arch->bloque_inicio;
        while (actual != -1) {
            int sig = d->bloques[actual].siguiente_bloque;
            d->bloques[actual].ocupado = false;
            d->bloques[actual].id_archivo = -1;
            d->bloques[actual].siguiente_bloque = -1;
            actual = sig;
        }
    } else if (d->mecanismo == INDEXADA) {
        for (int i = 0; i < arch->bloques_datos; i++) {
            int b = arch->tabla_indice[i];
            d->bloques[b].ocupado = false;
            d->bloques[b].id_archivo = -1;
        }
        d->bloques[arch->bloque_indice].ocupado = false;
        d->bloques[arch->bloque_indice].es_indice = false;
        d->bloques[arch->bloque_indice].id_archivo = -1;
        free(arch->tabla_indice);
        arch->tabla_indice = NULL;
    }

    d->bloques_libres += arch->bloques_totales;
    d->archivos_activos--;
    d->archivos_eliminados++;
    arch->activo = false;
    return true;
}

int obtener_archivo_aleatorio(const Disco *d, unsigned int *seed) {
    if (d->archivos_activos <= 0) return -1;

    int objetivo = rand_r(seed) % d->archivos_activos;
    int contador = 0;
    for (int i = 0; i < d->num_archivos; i++) {
        if (d->archivos[i].activo) {
            if (contador == objetivo) {
                return d->archivos[i].id_archivo;
            }
            contador++;
        }
    }
    return -1;
}

double calcular_fragmentacion_externa(const Disco *d) {
    if (d->mecanismo != CONTIGUA || d->bloques_libres == 0) {
        return 0.0;
    }

    int max_hueco = 0;
    int hueco_actual = 0;

    for (int i = 0; i < d->total_bloques; i++) {
        if (!d->bloques[i].ocupado) {
            hueco_actual++;
            if (hueco_actual > max_hueco) {
                max_hueco = hueco_actual;
            }
        } else {
            hueco_actual = 0;
        }
    }

    return (1.0 - ((double)max_hueco / (double)d->bloques_libres)) * 100.0;
}

void imprimir_estado_archivo(const Disco *d, int id_archivo) {
    for (int i = 0; i < d->num_archivos; i++) {
        if (d->archivos[i].activo && d->archivos[i].id_archivo == id_archivo) {
            const Archivo *a = &d->archivos[i];
            printf("  -> Archivo #%d (%d KB) | Bloques totales: %d | ",
                   a->id_archivo, a->tamano_kb, a->bloques_totales);
            if (d->mecanismo == CONTIGUA) {
                printf("Rango fisico: [%d..%d]\n",
                       a->bloque_inicio, a->bloque_inicio + a->bloques_totales - 1);
            } else if (d->mecanismo == ENLAZADA) {
                printf("Cadena: ");
                int curr = a->bloque_inicio;
                while (curr != -1) {
                    printf("%d%s", curr, d->bloques[curr].siguiente_bloque != -1 ? " -> " : "\n");
                    curr = d->bloques[curr].siguiente_bloque;
                }
            } else {
                printf("Indice: [%d] -> Datos: [", a->bloque_indice);
                for (int j = 0; j < a->bloques_datos; j++) {
                    printf("%d%s", a->tabla_indice[j], j < a->bloques_datos - 1 ? ", " : "]\n");
                }
            }
            return;
        }
    }
}

ResultadoAcceso acceder_posicion_logica(Disco *d, int id_archivo, long long pos_logica_bytes) {
    ResultadoAcceso res = {false, id_archivo, 0, pos_logica_bytes, -1, -1, 0};

    const Archivo *arch = NULL;
    for (int i = 0; i < d->num_archivos; i++) {
        if (d->archivos[i].activo && d->archivos[i].id_archivo == id_archivo) {
            arch = &d->archivos[i];
            break;
        }
    }

    if (!arch) return res;

    long long tamano_bytes = (long long)arch->tamano_kb * 1024;
    if (pos_logica_bytes < 0 || pos_logica_bytes >= tamano_bytes) {
        return res;
    }

    res.tamano_archivo_kb = arch->tamano_kb;

    if (d->mecanismo == CONTIGUA) {
        long long bytes_bloque = (long long)d->bloque_kb * 1024;
        int bloque_logico = (int)(pos_logica_bytes / bytes_bloque);
        res.bloque_logico = bloque_logico;
        res.bloque_fisico = arch->bloque_inicio + bloque_logico;
        res.accesos_disco = 1;
        res.exito = true;
    } else if (d->mecanismo == ENLAZADA) {
        long long bytes_utiles = ((long long)d->bloque_kb * 1024) - TAMANO_PUNTERO_BYTES;
        int bloque_logico = (int)(pos_logica_bytes / bytes_utiles);
        int actual = arch->bloque_inicio;
        int accesos = 1;

        for (int paso = 0; paso < bloque_logico && actual != -1; paso++) {
            actual = d->bloques[actual].siguiente_bloque;
            accesos++;
        }

        if (actual != -1) {
            res.bloque_logico = bloque_logico;
            res.bloque_fisico = actual;
            res.accesos_disco = accesos;
            res.exito = true;
        }
    } else if (d->mecanismo == INDEXADA) {
        long long bytes_bloque = (long long)d->bloque_kb * 1024;
        int bloque_logico = (int)(pos_logica_bytes / bytes_bloque);
        if (bloque_logico < arch->bloques_datos) {
            res.bloque_logico = bloque_logico;
            res.bloque_fisico = arch->tabla_indice[bloque_logico];
            res.accesos_disco = 2;
            res.exito = true;
        }
    }

    if (res.exito) {
        d->total_operaciones_acceso++;
        d->total_accesos_disco += res.accesos_disco;
    }

    return res;
}
int obtener_tamano_archivo(const Disco *d, int id_archivo) {
    for (int i = 0; i < d->num_archivos; i++) {
        if (d->archivos[i].activo && d->archivos[i].id_archivo == id_archivo) {
            return d->archivos[i].tamano_kb;
        }
    }
    return -1;
}

void imprimir_estadisticas_finales(const Disco *d) {
    int bloques_ocupados = d->total_bloques - d->bloques_libres;
    double utilizacion = ((double)bloques_ocupados / (double)d->total_bloques) * 100.0;
    double frag_externa = calcular_fragmentacion_externa(d);
    double promedio_accesos = (d->total_operaciones_acceso > 0)
        ? ((double)d->total_accesos_disco / (double)d->total_operaciones_acceso)
        : 0.0;

    const char *nombre_mec = (d->mecanismo == CONTIGUA) ? "Contigua" :
                             (d->mecanismo == ENLAZADA) ? "Enlazada" : "Indexada";

    printf("\n======================================================\n");
    printf("          ESTADISTICAS FINALES DE SIMULACION          \n");
    printf("======================================================\n");
    printf("Mecanismo de asignacion : %s\n", nombre_mec);
    printf("Utilizacion del disco   : %.2f%% (%d / %d bloques ocupados)\n",
           utilizacion, bloques_ocupados, d->total_bloques);
    printf("Archivos creados        : %d\n", d->archivos_creados);
    printf("Archivos eliminados     : %d\n", d->archivos_eliminados);
    printf("Archivos activos        : %d\n", d->archivos_activos);
    printf("Fragmentacion externa   : %.2f%%\n", frag_externa);
    printf("Busquedas realizadas    : %lld\n", d->total_operaciones_acceso);
    printf("Promedio accesos/busq.  : %.2f accesos a disco\n", promedio_accesos);
    printf("======================================================\n");
}