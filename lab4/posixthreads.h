#ifndef POSIXTHREADS_H
#define POSIXTHREADS_H

#include <pthread.h>     // для работы с POSIX потоками (pthread_create, pthread_join)
#include <semaphore.h>   // для работы с семафорами (sem_init, sem_wait, sem_post)

// Структура задачи
typedef struct task
{
    void (*function)(void* p);   // указатель на функцию, которую выполнит поток
    void* data;                  // данные, передаваемые в функцию
    struct task* next;           // указатель на следующую задачу в очереди
} task;

// Объявления функций API пула потоков
void pool_init(void);                                             // инициализация пула: создание потоков и очереди
int pool_submit(void (*somefunction)(void* p), void* p);         // отправка задачи в пул
void pool_shutdown(void);                                        // завершение пула: остановка потоков и очистка

#endif