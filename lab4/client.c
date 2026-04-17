#include <stdio.h>      // для printf
#include <stdlib.h>     // для malloc, free
#include <unistd.h>     // для usleep (замена Sleep в Linux)
#include <locale.h>     // для setlocale
#include "posixthreads.h" 

// Структура для передачи данных в задачи
typedef struct data {
    int a;      // первый аргумент
    int b;      // второй аргумент
    int id;     // идентификатор задачи
} data_t;

// Функция сложения (выполняется потоком из пула)
void add(void* param) {
    data_t* temp = (data_t*)param;  // преобразуем void* в указатель на структуру

    if (temp != NULL) {  // проверка на корректность указателя
        printf("[Задача %d] Поток %lu: %d + %d = %d\n",
            temp->id,
            (unsigned long)pthread_self(),  // ID потока, выполняющего задачу
            temp->a,
            temp->b,
            temp->a + temp->b);
    }
    usleep(100000);  // задержка 100 мс (Sleep в Windows -> usleep в Linux)
}

// Функция умножения (выполняется потоком из пула)
void multiply(void* param) {
    data_t* temp = (data_t*)param;  // преобразуем void* в указатель на структуру

    if (temp != NULL) {  // проверка на корректность указателя
        printf("[Задача %d] Поток %lu: %d * %d = %d\n",
            temp->id,
            (unsigned long)pthread_self(),  // ID потока, выполняющего задачу
            temp->a,
            temp->b,
            temp->a * temp->b);
    }
    usleep(100000);  // задержка 100 мс
}

int main(void) {
    setlocale(LC_ALL, "Russian");  // устанавливаем русскую локаль
    int i;                      // счетчик для циклов
    data_t* work = NULL;        // указатель на данные для задач
    
    printf("=== Тестирование пула потоков ===\n\n");

    // Инициализация пула (создание потоков, очереди, синхронизации)
    pool_init();

    printf("Отправка 5 задач на сложение...\n");
    for (i = 1; i <= 5; i++) {
        // Выделение памяти для данных задачи
        work = (data_t*)malloc(sizeof(data_t));
        if (work == NULL) {  // проверка успешности выделения памяти
            printf("  Не удалось выделить память для задачи %d\n", i);
            continue;  // переходим к следующей итерации
        }

        // Заполнение данных задачи
        work->a = i;
        work->b = i * 7;
        work->id = i;

        // Отправка задачи в пул
        if (pool_submit(&add, work) == 0) {
            printf("  Задача %d успешно отправлена\n", i);
        }
        else {
            printf("  Не удалось отправить задачу %d\n", i);
            free(work);  // освобождаем память, если задача не отправлена
        }
    }

    usleep(1000000);  // задержка 1 секунда (1000000 милисекунд)

    printf("\nОтправка 3 задач на умножение...\n");
    for (i = 6; i <= 8; i++) {
        // Выделение памяти для данных задачи
        work = (data_t*)malloc(sizeof(data_t));
        if (work == NULL) {  // проверка успешности выделения памяти
            printf("  Не удалось выделить память для задачи %d\n", i);
            continue;  // переходим к следующей итерации
        }

        // Заполнение данных задачи
        work->a = i;
        work->b = i * 2;
        work->id = i;

        // Отправка задачи в пул
        if (pool_submit(&multiply, work) == 0) {
            printf("  Задача %d успешно отправлена\n", i);
        }
        else {
            printf("  Не удалось отправить задачу %d\n", i);
            free(work);  // освобождаем память, если задача не отправлена
        }
    }

    printf("\nОжидание выполнения задач...\n");
    usleep(2000000);  // задержка 2 секунды

    // Завершение работы пула (остановка потоков и очистка)
    pool_shutdown();

    printf("\nПрограмма успешно завершена.\n");
    return 0;  // успешное завершение программы
}