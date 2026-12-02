# Tarea 3: Simulador de Gestión de Almacenamiento Secundario
**Sistemas Operativos — Universidad Diego Portales**  
**Autor:** David Benjamin Fuentes Castro

## Descripción
Simulador concurrente en C (estándar C17 y POSIX Threads) que modela la administración de bloques en almacenamiento secundario bajo tres esquemas de asignación: **contigua**, **enlazada** e **indexada**. El sistema divide un disco lógico en bloques de tamaño fijo y simula en tiempo real la creación, eliminación y acceso aleatorio a archivos, contabilizando fragmentación externa y costo de accesos a disco.

---

## Compilación y Ejecución
El proyecto incluye un `Makefile` configurado con las banderas estrictas exigidas (`-Wall -Wextra -std=c17 -pthread`).

1. **Compilar:**
   ```bash
   make
