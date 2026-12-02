# Tarea 3: Simulador de Gestión de Almacenamiento Secundario

**Sistemas Operativos — Universidad Diego Portales**  
**Autor:** David Benjamin Fuentes Castro

## Descripción

Simulador concurrente en C (estándar C17 y POSIX Threads) que modela la administración de bloques en almacenamiento secundario bajo tres esquemas de asignación: **contigua**, **enlazada** e **indexada**. El sistema divide un disco lógico en bloques de tamaño fijo y simula en tiempo real la creación, eliminación y acceso aleatorio a archivos, contabilizando la fragmentación externa y el costo de accesos a disco.

---

## Compilación y Ejecución

El proyecto incluye un `Makefile` configurado con las banderas estrictas exigidas (`-Wall -Wextra -std=c17 -pthread`).

1. **Compilar el proyecto:**
   ```bash
   make
   ```
2. **Ejecutar el simulador:**
   ```bash
   ./simulador
   ```
3. **Limpiar archivos binarios:**
   ```bash
   make clean
   ```

### Parámetros de Entrada (Interactivos)

Al iniciar la ejecución, el programa solicita y valida por consola:
* **Tamaño del disco (MB):** Capacidad total del dispositivo lógico (`> 0`).
* **Tamaño de cada bloque (KB):** Unidad mínima de asignación (`> 0` y `<= tamaño del disco en KB`).
* **Mecanismo de asignación:** `1` (Contigua), `2` (Enlazada) o `3` (Indexada).
* **Tamaño mínimo y máximo de archivo (KB):** Rango válido (`min > 0` y `max >= min`) dentro del cual se generan tamaños aleatorios.

---

## Estructura del Código y Funciones Implementadas

### `disco.h` y `disco.c` (Gestión lógica del disco)
* `inicializar_disco` / `liberar_disco`: Reservan y liberan dinámicamente el arreglo de bloques lógicos, la tabla de archivos activos y el `pthread_mutex_t` que protege el estado compartido.
* `crear_archivo`: Genera el registro del archivo y delega la asignación según el mecanismo activo (`asignar_contigua`, `asignar_enlazada` o `asignar_indexada`).
* `eliminar_archivo`: Libera todos los bloques de datos (y el bloque índice si corresponde) asociados a un archivo activo.
* `acceder_posicion_logica`: Traduce un desplazamiento lógico en bytes al bloque físico correspondiente y calcula el costo en accesos a disco.
* `calcular_fragmentacion_externa`: Calcula el porcentaje de espacio libre no utilizable de forma contigua.
* `imprimir_estadisticas_finales`: Muestra el resumen de utilización del disco, archivos creados/eliminados, fragmentación externa y promedio de accesos.

### `main.c` (Concurrencia y eventos periódicos)
* `hilo_creacion`: Crea archivos con tamaño aleatorio cada **2 segundos** desde `t = 0s`. Detiene la simulación si no hay espacio suficiente o si la fragmentación externa impide la asignación contigua.
* `hilo_eliminacion`: A partir de `t = 30s`, elimina un archivo activo aleatorio cada **5 segundos**.
* `hilo_acceso`: A partir de `t = 30s`, selecciona un archivo activo y una posición lógica aleatoria en bytes cada **5 segundos**, mostrando su bloque físico y accesos requeridos.

---

## Decisiones de Diseño

1. **Asignación Contigua (*First-Fit*):** Se eligió el algoritmo *First-Fit* para asignar la primera secuencia de $\lceil \text{TamañoArchivo} / \text{TamañoBloque} \rceil$ bloques libres consecutivos, minimizando el tiempo de búsqueda frente a *Best-Fit*. No posee sobrecarga (*overhead*) de punteros.
2. **Sobrecarga (*Overhead*) en Enlazada e Indexada:**
   * En **asignación enlazada**, cada bloque reserva `4 bytes` (`TAMANO_PUNTERO_BYTES`) para almacenar el identificador del siguiente bloque (`siguiente_bloque`), dejando `(Bloque_KB * 1024) - 4` bytes útiles para datos.
   * En **asignación indexada**, cada archivo reserva **1 bloque índice exclusivo** donde se almacena la tabla de direcciones físicas (`tabla_indice`), además de los bloques necesarios para sus datos.
3. **Costo de Accesos a Disco:**
   * **Contigua:** `1` acceso (cálculo directo `bloque_inicio + bloque_logico`).
   * **Enlazada:** `bloque_logico + 1` accesos (recorrido secuencial de la lista desde `bloque_inicio`).
   * **Indexada:** `2` accesos (`1` lectura del bloque índice en disco + `1` lectura del bloque de datos).
4. **Cálculo de Fragmentación Externa:** Se define como $\left(1 - \frac{\text{mayor hueco libre contiguo}}{\text{total de bloques libres}}\right) \times 100$. En los modos enlazado e indexado es `0.00%` al permitir bloques no contiguos.

5. **Video Demostrativo:**
*https://youtu.be/JTzcs7viPl0

7. **Sincronización y Cierre Limpio:** Todas las operaciones sobre el disco están protegidas mediante exclusión mutua (`pthread_mutex_t`). Las esperas periódicas (`esperar_segundos`) se implementan con intervalos de `100 ms` mediante `nanosleep`, permitiendo que los hilos de eliminación y acceso terminen de inmediato cuando el hilo de creación detecta el fin de la simulación.
