#include <stdio.h>
#include <stdlib.h>
#include "disco.h"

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

    int f1 = crear_archivo(&disco, disco.min_archivo_kb);
    int f2 = crear_archivo(&disco, disco.max_archivo_kb);
    int f3 = crear_archivo(&disco, disco.min_archivo_kb);

    imprimir_estado_archivo(&disco, f1);
    imprimir_estado_archivo(&disco, f2);
    imprimir_estado_archivo(&disco, f3);

    ResultadoAcceso acc = acceder_posicion_logica(&disco, f2, 13000);
    if (acc.exito) {
        printf("[ACCESO] Archivo #%d | Pos. logica: %lld B (Bloque logico %d) -> Bloque fisico: %d | Accesos: %d\n",
               acc.id_archivo, acc.posicion_logica_bytes, acc.bloque_logico, acc.bloque_fisico, acc.accesos_disco);
    }

    eliminar_archivo(&disco, f2);
    printf("[INFO] Eliminado Archivo #%d | Bloques libres: %d/%d | Frag. externa: %.2f%%\n",
           f2, disco.bloques_libres, disco.total_bloques, calcular_fragmentacion_externa(&disco));

    liberar_disco(&disco);
    return 0;
}