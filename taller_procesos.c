#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>

/* =========================================================================
   Función: leer_enteros
   -------------------------------------------------------------------------
   Propósito:
   Lee una cantidad N de enteros desde un archivo de texto y los guarda
   en un arreglo dinámico usando malloc(). Se valida la existencia del
   archivo, la memoria y el contenido.

   Parámetros:
     - archivo[]: nombre del archivo a abrir
     - N: cantidad de números que se deben leer
     - out_vec: dirección donde se guardará el puntero al arreglo creado

   Retorna:
     - 0 si la lectura se hizo correctamente
     - -1 si ocurrió un error (archivo no existe o datos inválidos)
   ========================================================================= */

int leer_enteros(char archivo[], int N, int **out_vec) {

    // Validar que los parámetros sean correctos
    if (N <= 0 || archivo == NULL || out_vec == NULL) {
        return -1;
    }

    // Abrir el archivo en modo lectura
    FILE *f = fopen(archivo, "r");
    if (f == NULL) {
        printf("No se pudo abrir el archivo %s\n", archivo);
        return -1;
    }

    // Reservar espacio de memoria dinámica para N enteros
    int *v = (int*) malloc(N * sizeof(int));
    if (v == NULL) {
        printf("Error: no hay memoria disponible para %d enteros\n", N);
        fclose(f);
        return -1;
    }

    // Leer los valores numéricos del archivo
    for (int i = 0; i < N; i++) {
        if (fscanf(f, "%d", &v[i]) != 1) {
            printf("Error: el archivo %s no tiene %d enteros válidos (falló en i=%d)\n",
                   archivo, N, i);
            free(v);
            fclose(f);
            return -1;
        }
    }

    // Cerrar el archivo y devolver el arreglo leído
    fclose(f);
    *out_vec = v;
    return 0;
}

/* =========================================================================
   Función: suma_int
   -------------------------------------------------------------------------
   Calcula la suma total de los valores contenidos en un arreglo de enteros.

   Parámetros:
     - v[]: arreglo con los valores
     - n: tamaño del arreglo

   Retorna:
     - La suma total de los elementos del arreglo
   ========================================================================= */

int suma_int(int v[], int n) {
    int s = 0;
    for (int i = 0; i < n; i++) {
        s = s + v[i];
    }
    return s;
}

/* =========================================================================
   Main
   -------------------------------------------------------------------------
   Descripción general:
   El programa crea una jerarquía de procesos usando fork():
     - El proceso padre crea dos hijos.
     - El primer hijo crea a su vez un nieto.
   Cada proceso cumple una tarea específica:
     • Nieto: calcula la suma del primer archivo (sumaA)
     • Segundo hijo: calcula la suma del segundo archivo (sumaB)
     • Primer hijo: calcula la suma total (sumaA + sumaB)
     • Padre: recibe e imprime todos los resultados usando pipes

   El programa demuestra paso de argumentos, lectura dinámica,
   uso de procesos y comunicación entre ellos (IPC).
   ========================================================================= */

int main(int argc, char *argv[]) {

    // Verificar que se pasen los 4 argumentos requeridos
    if (argc != 5) {
        printf("Uso: %s N1 archivo00 N2 archivo01\n", argv[0]);
        return 1;
    }

    // Guardar los argumentos en variables
    int N1 = atoi(argv[1]);
    char *archivo00 = argv[2];
    int N2 = atoi(argv[3]);
    char *archivo01 = argv[4];

    // Validar los tamaños
    if (N1 <= 0 || N2 <= 0) {
        printf("Error: N1 y N2 deben ser valores positivos.\n");
        return 1;
    }

    // Punteros para los dos arreglos dinámicos
    int *A = NULL;
    int *B = NULL;

    // Leer los archivos de entrada
    if (leer_enteros(archivo00, N1, &A) != 0) {
        return 1;
    }

    if (leer_enteros(archivo01, N2, &B) != 0) {
        free(A);
        return 1;
    }

    /* ============================================================
       Creación de los pipes
       ------------------------------------------------------------
       Cada pipe será un canal de comunicación unidireccional.
       Se usarán tres:
         1. p_nieto:   comunica al nieto con el padre (sumaA)
         2. p_hijo2:   comunica al segundo hijo con el padre (sumaB)
         3. p_hijo1:   comunica al primer hijo con el padre (suma total)
       ============================================================ */

    int p_nieto[2];
    int p_hijo2[2];
    int p_hijo1[2];

    if (pipe(p_nieto) == -1) {
        printf("Error creando el pipe del nieto\n");
        free(A);
        free(B);
        return 1;
    }

    if (pipe(p_hijo2) == -1) {
        printf("Error creando el pipe del segundo hijo\n");
        free(A);
        free(B);
        return 1;
    }

    if (pipe(p_hijo1) == -1) {
        printf("Error creando el pipe del primer hijo\n");
        free(A);
        free(B);
        return 1;
    }

    /* ============================================================
       PRIMER HIJO
       ------------------------------------------------------------
       Se crea el primer hijo, el cual posteriormente generará
       un proceso nieto. El hijo calcula la suma total y el nieto
       la suma del primer archivo.
       ============================================================ */

    pid_t pid_hijo1 = fork();

    if (pid_hijo1 < 0) {
        printf("Error al crear el primer hijo\n");
        free(A);
        free(B);
        return 1;
    }

    if (pid_hijo1 == 0) {

        // Este bloque lo ejecuta el primer hijo

        close(p_nieto[0]);
        close(p_hijo2[0]);
        close(p_hijo2[1]);
        close(p_hijo1[0]);

        // Crear el proceso nieto dentro del primer hijo

        pid_t pid_nieto = fork();

        if (pid_nieto < 0) {
            printf("Error al crear el nieto\n");
        }

        // ====================== PROCESO NIETO ======================

        if (pid_nieto == 0) {
            int sumaA = suma_int(A, N1);           // Calcula suma del primer arreglo
            int w = (int)write(p_nieto[1], &sumaA, sizeof(int));

            if (w != (int)sizeof(int)) {
                printf("Nieto: error al enviar sumaA\n");
            }

            close(p_nieto[1]);
            _exit(0);  // Termina el proceso nieto
        }

        // ===================== PRIMER HIJO (continúa) =====================

        else {

            // Calcula la suma total (archivo00 + archivo01)
            int sumaA_local = suma_int(A, N1);
            int sumaB_local = suma_int(B, N2);
            int suma_total = sumaA_local + sumaB_local;

            // Enviar la suma total al padre
            int w2 = (int)write(p_hijo1[1], &suma_total, sizeof(int));

            if (w2 != (int)sizeof(int)) {
                printf("Hijo1: error al enviar la suma total\n");
            }

            // Cierre de pipes no usados
            close(p_hijo1[1]);
            close(p_nieto[1]);

            // Espera a que el nieto finalice
            int st_nieto = 0;
            waitpid(pid_nieto, &st_nieto, 0);
            _exit(0);
        }
    }

    /* ============================================================
       SEGUNDO HIJO
       ------------------------------------------------------------
       Calcula la suma de los valores del segundo archivo y la
       envía al padre por su pipe correspondiente.
       ============================================================ */

    pid_t pid_hijo2 = fork();

    if (pid_hijo2 < 0) {
        printf("Error al crear el segundo hijo\n");
        close(p_nieto[0]); close(p_nieto[1]);
        close(p_hijo1[0]); close(p_hijo1[1]);
        close(p_hijo2[0]); close(p_hijo2[1]);
        free(A); free(B);
        return 1;
    }

    if (pid_hijo2 == 0) {
        close(p_nieto[0]);
        close(p_nieto[1]);
        close(p_hijo1[0]);
        close(p_hijo1[1]);
        close(p_hijo2[0]);

        int sumaBv = suma_int(B, N2);  // Calcular la suma del segundo archivo
        int w3 = (int)write(p_hijo2[1], &sumaBv, sizeof(int));

        if (w3 != (int)sizeof(int)) {
            printf("Hijo2: error al enviar sumaB\n");
        }

        close(p_hijo2[1]);
        _exit(0);
    }

    /* ============================================================
       PROCESO PADRE
       ------------------------------------------------------------
       El padre solo lee los resultados de los tres procesos hijos
       a través de los pipes y muestra los resultados finales.
       ============================================================ */

    close(p_nieto[1]);
    close(p_hijo2[1]);
    close(p_hijo1[1]);

    int sumaA_rec = 0;
    int sumaB_rec = 0;
    int sumaTotal_rec = 0;

    // Leer suma del nieto
    int rA = (int)read(p_nieto[0], &sumaA_rec, sizeof(int));
    if (rA != (int)sizeof(int)) {
        printf("Padre: no se pudo leer sumaA completa\n");
    }

    // Leer suma del segundo hijo
    int rB = (int)read(p_hijo2[0], &sumaB_rec, sizeof(int));
    if (rB != (int)sizeof(int)) {
        printf("Padre: no se pudo leer sumaB completa\n");
    }

    // Leer suma total del primer hijo
    int rT = (int)read(p_hijo1[0], &sumaTotal_rec, sizeof(int));
    if (rT != (int)sizeof(int)) {
        printf("Padre: no se pudo leer suma total completa\n");
    }

    // Cierre de pipes de lectura
    close(p_nieto[0]);
    close(p_hijo2[0]);
    close(p_hijo1[0]);

    // Esperar a los hijos directos
    int st1 = 0;
    int st2 = 0;

    waitpid(pid_hijo1, &st1, 0);
    waitpid(pid_hijo2, &st2, 0);

    // Mostrar en pantalla los resultados obtenidos
    printf("\nResultados:\n");
    printf("  sumaA (archivo00)  = %d\n", sumaA_rec);
    printf("  sumaB (archivo01)  = %d\n", sumaB_rec);
    printf("  suma total (A+B)   = %d\n", sumaTotal_rec);

    // Liberar memoria dinámica
    free(A);
    free(B);

    return 0;
}




