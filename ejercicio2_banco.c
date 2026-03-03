#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <time.h>

#define TRANSACCIONES_POR_CAJERO 20
#define NUM_CAJEROS 4

// SALDO GLOBAL COMPARTIDO
static double saldo_global = 100.00;

// MUTEX PARA PROTEGER EL ACCESO AL SALDO
static pthread_mutex_t mutex_saldo = PTHREAD_MUTEX_INITIALIZER;

typedef enum
{
    DEPOSITO = 0,
    RETIRO = 1
} TipoOperacion;

typedef struct
{
    int id_cajero;
    TipoOperacion tipo;
    double monto;
    int min_ms;
    int max_ms;
} CajeroArgs;

// GENERA NÚMERO ALEATORIO ENTRE a Y b
static int rand_en_rango(int a, int b)
{
    return a + (rand() % (b - a + 1));
}

// SIMULA TIEMPO DE PROCESAMIENTO DEL CAJERO
static void dormir_random_ms(int min_ms, int max_ms)
{
    int ms = rand_en_rango(min_ms, max_ms);
    usleep(ms * 1000);
}

static void *cajero_thread(void *ptr)
{
    CajeroArgs *arg = (CajeroArgs *)ptr;

    for (int i = 1; i <= TRANSACCIONES_POR_CAJERO; i++)
    {

        dormir_random_ms(arg->min_ms, arg->max_ms);

        pthread_mutex_lock(&mutex_saldo);

        // VARIABLE TEMPORAL PARA TRABAJAR EL VALOR GLOBAL
        double saldo_temp = saldo_global;

        if (arg->tipo == DEPOSITO)
        {

            saldo_temp += arg->monto;
            saldo_global = saldo_temp;

            printf("[CAJERO %d] DEPÓSITO Q%.2f | TRANSACCIÓN %02d | SALDO: Q%.2f\n",
                   arg->id_cajero, arg->monto, i, saldo_global);
        }
        else
        {

            if (saldo_temp - arg->monto < 0.0)
            {

                printf("[CAJERO %d] RETIRO Q%.2f | TRANSACCIÓN %02d | RECHAZADO (SALDO: Q%.2f)\n",
                       arg->id_cajero, arg->monto, i, saldo_temp);
            }
            else
            {

                saldo_temp -= arg->monto;
                saldo_global = saldo_temp;

                printf("[CAJERO %d] RETIRO Q%.2f | TRANSACCIÓN %02d | SALDO: Q%.2f\n",
                       arg->id_cajero, arg->monto, i, saldo_global);
            }
        }

        pthread_mutex_unlock(&mutex_saldo);
    }

    return NULL;
}

int main(void)
{
    srand((unsigned)time(NULL));

    // DÍGITOS DEL REGISTRO ACADEMICO 202031554
    const int d5 = 3; // CAJERO 1 DEPÓSITO
    const int d6 = 1; // CAJERO 2 DEPÓSITO
    const int d7 = 5; // CAJERO 3 RETIRO
    const int d8 = 5; // CAJERO 4 RETIRO

    printf("SALDO INICIAL: Q%.2f\n\n", saldo_global);
    printf("REGISTRO ACADEMICO: 202031554:\n");
    printf("  CAJERO 1 DEPÓSITA: Q%d\n", d5);
    printf("  CAJERO 2 DEPÓSITA: Q%d\n", d6);
    printf("  CAJERO 3 RETIRA:   Q%d\n", d7);
    printf("  CAJERO 4 RETIRA:   Q%d\n\n", d8);

    pthread_t hilos[NUM_CAJEROS];
    CajeroArgs args[NUM_CAJEROS];

    args[0] = (CajeroArgs){.id_cajero = 1, .tipo = DEPOSITO, .monto = d5, .min_ms = 60, .max_ms = 200};
    args[1] = (CajeroArgs){.id_cajero = 2, .tipo = DEPOSITO, .monto = d6, .min_ms = 80, .max_ms = 240};
    args[2] = (CajeroArgs){.id_cajero = 3, .tipo = RETIRO, .monto = d7, .min_ms = 70, .max_ms = 220};
    args[3] = (CajeroArgs){.id_cajero = 4, .tipo = RETIRO, .monto = d8, .min_ms = 90, .max_ms = 260};

    for (int i = 0; i < NUM_CAJEROS; i++)
    {
        pthread_create(&hilos[i], NULL, cajero_thread, &args[i]);
    }

    for (int i = 0; i < NUM_CAJEROS; i++)
    {
        pthread_join(hilos[i], NULL);
    }

    printf("\n=====================================\n");
    printf("SALDO FINAL DESPUÉS DE TODOS LOS HILOS: Q%.2f\n", saldo_global);
    printf("=====================================\n");

    return 0;
}