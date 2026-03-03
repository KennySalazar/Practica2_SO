#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <time.h>

// DEFINIMOS LOS 3 MATERIALES QUE VAMOS A MANEJAR EN LA BÓVEDA
typedef enum
{
    TRIGO = 0,
    CARNE = 1,
    FRUTAS_VERDURAS = 2
} Material;

// NOMBRES BONITOS PARA MOSTRAR EN CONSOLA
static const char *NOMBRE_MAT[] = {"Trigo", "Carne", "Frutas y Verduras"};

// ESTA ESTRUCTURA ES LA "BÓVEDA": AQUÍ VIVE EL STOCK, LAS CAPACIDADES Y LOS CONTADORES
typedef struct
{
    int stock[3]; // CUÁNTO HAY ACTUALMENTE DE CADA MATERIAL
    int cap[3];   // CUÁNTO ES EL MÁXIMO PERMITIDO DE CADA MATERIAL

    long total_producido[3]; // TOTAL PRODUCIDO POR MATERIAL (SUMA DE TODO LO QUE SÍ SE GUARDÓ)
    long total_consumido[3]; // TOTAL CONSUMIDO POR MATERIAL (SUMA DE TODO LO QUE SÍ SE RETIRÓ)

    long veces_sin_stock[3];         // CUÁNTAS VECES UN CONSUMIDOR QUISO SACAR PERO NO ALCANZÓ
    long veces_boveda_llena[3];      // CUÁNTAS VECES UN PRODUCTOR QUISO METER PERO NO CABÍA
    long veces_alcanzo_capacidad[3]; // CUÁNTAS VECES QUEDÓ EXACTAMENTE LLENA LA BÓVEDA PARA ESE MATERIAL

    pthread_mutex_t mutex_boveda; // ESTE ES EL CANDADO PARA QUE SOLO UN HILO ENTRE A LA VEZ
} Boveda;

// ESTO SON LOS DATOS QUE LE PASAMOS A CADA HILO (PRODUCTOR O CONSUMIDOR)
typedef struct
{
    Boveda *b;    // PUNTERO A LA BÓVEDA
    Material mat; // QUÉ MATERIAL MANEJA ESE HILO
    int id;       // ID DEL HILO (SOLO PARA IMPRIMIR BONITO)
    int rondas;   // CUÁNTAS VECES VA A INTENTAR PRODUCIR O CONSUMIR
} Args;

// FUNCIÓN PARA SACAR UN NÚMERO RANDOM ENTRE a Y b (INCLUYENDO AMBOS)
static int rand_en_rango(int a, int b)
{
    return a + (rand() % (b - a + 1));
}

// AQUÍ SIMULAMOS TIEMPO DE TRABAJO: EL HILO "DUERME" ENTRE min_ms Y max_ms MILISEGUNDOS
static void dormir_random_ms(int min_ms, int max_ms)
{
    int ms = rand_en_rango(min_ms, max_ms);
    usleep(ms * 1000);
}

// FUNCIÓN QUE EJECUTAN LOS HILOS PRODUCTORES
void *productor(void *ptr)
{
    Args *arg = (Args *)ptr;
    Boveda *b = arg->b;
    Material m = arg->mat;

    // CADA PRODUCTOR HACE VARIOS INTENTOS DE PRODUCIR
    for (int i = 0; i < arg->rondas; i++)
    {
        // CANTIDAD QUE QUIERE PRODUCIR EN ESTA VUELTA (A DISCRECIÓN)
        int producir = rand_en_rango(2, 8);

        // AQUI ENTRAMOS A LA ZONA CRÍTICA: NADIE MÁS PUEDE TOCAR LA BÓVEDA A LA VEZ
        pthread_mutex_lock(&b->mutex_boveda);

        // VEMOS CUÁNTO ESPACIO QUEDA PARA ESE MATERIAL
        int espacio = b->cap[m] - b->stock[m];

        if (espacio <= 0)
        {
            // SI NO HAY ESPACIO, REGISTRAMOS EL EVENTO Y AVISAMOS EN CONSOLA
            b->veces_boveda_llena[m]++;
            printf("[PRODUCTOR %d] %s: NO PUDO ALMACENAR (%d). BÓVEDA LLENA (STOCK=%d/%d)\n",
                   arg->id, NOMBRE_MAT[m], producir, b->stock[m], b->cap[m]);
        }
        else
        {
            // SI HAY ESPACIO, SOLO METEMOS LO QUE QUEPA
            int real = (producir <= espacio) ? producir : espacio;

            // ACTUALIZAMOS STOCK Y CONTADOR DE PRODUCCIÓN
            b->stock[m] += real;
            b->total_producido[m] += real;

            printf("[PRODUCTOR %d] %s: DEPOSITÓ %d (STOCK=%d/%d)\n",
                   arg->id, NOMBRE_MAT[m], real, b->stock[m], b->cap[m]);

            // SI QUEDÓ JUSTO AL MÁXIMO, CONTAMOS QUE ALCANZÓ CAPACIDAD
            if (b->stock[m] == b->cap[m])
            {
                b->veces_alcanzo_capacidad[m]++;
            }

            // SI QUISO METER MÁS PERO SOLO CABÍA UNA PARTE, TAMBIÉN CUENTA COMO EVENTO DE "LLENO"
            if (real < producir)
            {
                b->veces_boveda_llena[m]++;
                printf("[PRODUCTOR %d] %s: INTENTÓ %d PERO SOLO CUP0 %d. QUEDÓ LLENA (STOCK=%d/%d)\n",
                       arg->id, NOMBRE_MAT[m], producir, real, b->stock[m], b->cap[m]);
            }
        }

        // SALIMOS DE LA ZONA CRÍTICA: YA OTRO HILO PUEDE ENTRAR
        pthread_mutex_unlock(&b->mutex_boveda);

        // SIMULAMOS QUE EL PRODUCTOR TARDA UN RATITO EN RECOLECTAR O TRAER MÁS MATERIAL
        dormir_random_ms(80, 220);
    }

    return NULL;
}

// FUNCIÓN QUE EJECUTAN LOS HILOS CONSUMIDORES
void *consumidor(void *ptr)
{
    Args *arg = (Args *)ptr;
    Boveda *b = arg->b;
    Material m = arg->mat;

    // CADA CONSUMIDOR HACE VARIOS INTENTOS DE CONSUMIR
    for (int i = 0; i < arg->rondas; i++)
    {
        // CANTIDAD QUE QUIERE SACAR EN ESTA VUELTA (A DISCRECIÓN)
        int consumir = rand_en_rango(1, 6);

        // ENTRAMOS A LA ZONA CRÍTICA PARA LEER Y MODIFICAR STOCK SIN PROBLEMAS
        pthread_mutex_lock(&b->mutex_boveda);

        if (b->stock[m] < consumir)
        {
            // SI NO ALCANZA EL STOCK, REGISTRAMOS Y AVISAMOS
            b->veces_sin_stock[m]++;
            printf("[CONSUMIDOR %d] %s: NO PUDO RETIRAR (%d). STOCK INSUFICIENTE (STOCK=%d)\n",
                   arg->id, NOMBRE_MAT[m], consumir, b->stock[m]);
        }
        else
        {
            // SI ALCANZA, SACAMOS Y SUMAMOS AL TOTAL CONSUMIDO
            b->stock[m] -= consumir;
            b->total_consumido[m] += consumir;

            printf("[CONSUMIDOR %d] %s: RETIRÓ %d (STOCK=%d/%d)\n",
                   arg->id, NOMBRE_MAT[m], consumir, b->stock[m], b->cap[m]);
        }

        // SALIMOS DE LA ZONA CRÍTICA
        pthread_mutex_unlock(&b->mutex_boveda);

        // SIMULAMOS QUE EL CONSUMIDOR TARDA UN RATITO EN PROCESAR EL MATERIAL
        dormir_random_ms(90, 260);
    }

    return NULL;
}

// AL FINAL, AQUÍ IMPRIMIMOS EL REPORTE COMO PIDE EL ENUNCIADO
static void imprimir_reporte(Boveda *b)
{
    printf("\n================= REPORTE FINAL =================\n");
    long producido_total = 0;
    long consumido_total = 0;

    for (int m = 0; m < 3; m++)
    {
        producido_total += b->total_producido[m];
        consumido_total += b->total_consumido[m];

        printf("\nMATERIAL: %s\n", NOMBRE_MAT[m]);
        printf("  CAPACIDAD: %d\n", b->cap[m]);
        printf("  STOCK FINAL: %d\n", b->stock[m]);
        printf("  TOTAL PRODUCIDO: %ld\n", b->total_producido[m]);
        printf("  TOTAL CONSUMIDO: %ld\n", b->total_consumido[m]);
        printf("  VECES SIN STOCK SUFICIENTE: %ld\n", b->veces_sin_stock[m]);
        printf("  VECES QUE NO SE PUDO ALMACENAR POR LLENO: %ld\n", b->veces_boveda_llena[m]);
        printf("  VECES QUE QUEDÓ EXACTAMENTE EN CAPACIDAD MÁXIMA: %ld\n", b->veces_alcanzo_capacidad[m]);
    }

    printf("\nTOTALES GENERALES:\n");
    printf("  UNIDADES PRODUCIDAS (TOTAL): %ld\n", producido_total);
    printf("  UNIDADES CONSUMIDAS (TOTAL): %ld\n", consumido_total);
    printf("=================================================\n");
}

int main(void)
{
    // SEMILLA PARA QUE LOS RANDOM CAMBIEN EN CADA EJECUCIÓN
    srand((unsigned)time(NULL));

    Boveda b;

    // INICIAMOS STOCK EN 0 PARA LOS 3 MATERIALES
    b.stock[TRIGO] = 0;
    b.stock[CARNE] = 0;
    b.stock[FRUTAS_VERDURAS] = 0;

    // RESETEAMOS CONTADORES
    for (int i = 0; i < 3; i++)
    {
        b.total_producido[i] = 0;
        b.total_consumido[i] = 0;
        b.veces_sin_stock[i] = 0;
        b.veces_boveda_llena[i] = 0;
        b.veces_alcanzo_capacidad[i] = 0;
    }

    // INICIALIZAMOS EL MUTEX (EL CANDADO)
    pthread_mutex_init(&b.mutex_boveda, NULL);

    // PEDIMOS LAS CAPACIDADES AL INICIO COMO DICE EL ENUNCIADO
    printf("INGRESE CAPACIDAD MÁXIMA PARA TRIGO: ");
    if (scanf("%d", &b.cap[TRIGO]) != 1 || b.cap[TRIGO] <= 0)
    {
        printf("CAPACIDAD INVÁLIDA.\n");
        return 1;
    }

    printf("INGRESE CAPACIDAD MÁXIMA PARA CARNE: ");
    if (scanf("%d", &b.cap[CARNE]) != 1 || b.cap[CARNE] <= 0)
    {
        printf("CAPACIDAD INVÁLIDA.\n");
        return 1;
    }

    printf("INGRESE CAPACIDAD MÁXIMA PARA FRUTAS Y VERDURAS: ");
    if (scanf("%d", &b.cap[FRUTAS_VERDURAS]) != 1 || b.cap[FRUTAS_VERDURAS] <= 0)
    {
        printf("CAPACIDAD INVÁLIDA.\n");
        return 1;
    }

    // CREAMOS 9 HILOS EN TOTAL: 3 PRODUCTORES Y 6 CONSUMIDORES
    pthread_t hilos[9];
    Args args[9];

    // CUÁNTAS VECES VA A INTENTAR CADA PRODUCTOR/CONSUMIDOR (PODÉS AJUSTARLO SI QUERÉS)
    const int RONDAS_PROD = 25;
    const int RONDAS_CONS = 18;

    // 3 PRODUCTORES (UNO POR MATERIAL)
    args[0] = (Args){.b = &b, .mat = TRIGO, .id = 1, .rondas = RONDAS_PROD};
    args[1] = (Args){.b = &b, .mat = CARNE, .id = 2, .rondas = RONDAS_PROD};
    args[2] = (Args){.b = &b, .mat = FRUTAS_VERDURAS, .id = 3, .rondas = RONDAS_PROD};

    pthread_create(&hilos[0], NULL, productor, &args[0]);
    pthread_create(&hilos[1], NULL, productor, &args[1]);
    pthread_create(&hilos[2], NULL, productor, &args[2]);

    // 6 CONSUMIDORES (DOS POR MATERIAL)
    args[3] = (Args){.b = &b, .mat = TRIGO, .id = 1, .rondas = RONDAS_CONS};
    args[4] = (Args){.b = &b, .mat = TRIGO, .id = 2, .rondas = RONDAS_CONS};

    args[5] = (Args){.b = &b, .mat = CARNE, .id = 3, .rondas = RONDAS_CONS};
    args[6] = (Args){.b = &b, .mat = CARNE, .id = 4, .rondas = RONDAS_CONS};

    args[7] = (Args){.b = &b, .mat = FRUTAS_VERDURAS, .id = 5, .rondas = RONDAS_CONS};
    args[8] = (Args){.b = &b, .mat = FRUTAS_VERDURAS, .id = 6, .rondas = RONDAS_CONS};

    pthread_create(&hilos[3], NULL, consumidor, &args[3]);
    pthread_create(&hilos[4], NULL, consumidor, &args[4]);
    pthread_create(&hilos[5], NULL, consumidor, &args[5]);
    pthread_create(&hilos[6], NULL, consumidor, &args[6]);
    pthread_create(&hilos[7], NULL, consumidor, &args[7]);
    pthread_create(&hilos[8], NULL, consumidor, &args[8]);

    // ESPERAMOS A QUE TODOS TERMINEN
    for (int i = 0; i < 9; i++)
    {
        pthread_join(hilos[i], NULL);
    }

    // IMPRIMIMOS EL REPORTE FINAL
    imprimir_reporte(&b);

    // LIMPIAMOS EL MUTEX AL FINAL
    pthread_mutex_destroy(&b.mutex_boveda);
    return 0;
}