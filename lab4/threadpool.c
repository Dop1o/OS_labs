#include <pthread.h>     // для pthread_create, pthread_join, pthread_mutex_*
#include <semaphore.h>   // для sem_init, sem_wait, sem_post, sem_destroy
#include <stdlib.h>      // для malloc, free
#include <stdio.h>       // для printf
#include <locale.h>      // для setlocale
#include "posixthreads.h"

#define NUMBER_OF_THREADS 3  // количество рабочих потоков в пуле
#define MAX_QUEUE_SIZE 100   // максимальный размер очереди задач

// Глобальные переменные состояния пула
static pthread_t threads[NUMBER_OF_THREADS];   // массив идентификаторов потоков
static task* queue_head = NULL;                // указатель на начало очереди (FIFO)
static task* queue_tail = NULL;                // указатель на конец очереди
static int queue_size = 0;                     // текущий размер очереди
static volatile int shutdown_flag = 0;         // флаг завершения пула (volatile для многопоточности)
static pthread_mutex_t queue_mutex;            // мьютекс для синхронизации доступа к очереди
static sem_t task_semaphore;                   // семафор для оповещения о наличии задач

// Добавление задачи в очередь (не потокобезопасная, требует мьютекса)
static int enqueue(task* t) {
    if (t == NULL) {         // проверка на корректность указателя
        return 1;            // возвращаем ошибку
    }

    t->next = NULL;          // следующей задачи пока нет (будет в конце)

    if (queue_head == NULL) { // если очередь пуста
        queue_head = t;       // голова указывает на новую задачу
        queue_tail = t;       // хвост указывает на новую задачу
    }
    else {                    // если очередь не пуста
        queue_tail->next = t; // текущий хвост указывает на новую задачу
        queue_tail = t;       // обновляем хвост на новую задачу
    }

    queue_size++;             // увеличиваем счетчик размера очереди
    return 0;                 // успешное выполнение
}

// Извлечение задачи из очереди (не потокобезопасная, требует мьютекса)
static task* dequeue(void) {
    if (queue_head == NULL) { // если очередь пуста
        return NULL;          // возвращаем NULL
    }

    task* t = queue_head;            // берем задачу из головы очереди
    queue_head = queue_head->next;   // перемещаем голову на следующую задачу

    if (queue_head == NULL) {        // если очередь стала пустой
        queue_tail = NULL;           // обнуляем хвост
    }

    queue_size--;                    // уменьшаем счетчик размера очереди
    t->next = NULL;                  // отвязываем задачу от очереди
    return t;                        // возвращаем извлеченную задачу
}

// Функция рабочего потока (выполняется каждым потоком в пуле)
static void* worker(void* param) {
    (void)param;  // подавляем предупреждение о неиспользуемом параметре

    while (1) {   // бесконечный цикл работы потока
        // Ожидание доступной задачи (блокируется, если семафор = 0)
        sem_wait(&task_semaphore);   // ТОЧКА ОТМЕНЫ - позволяет завершить ожидающий поток

        if (shutdown_flag) {         // если получен сигнал завершения
            return NULL;             // выходим из потока
        }

        // Захват мьютекса для безопасного доступа к очереди
        pthread_mutex_lock(&queue_mutex);

        task* t = dequeue();         // извлекаем задачу из очереди

        // Освобождение мьютекса
        pthread_mutex_unlock(&queue_mutex);

        if (t != NULL) {                // если задача успешно получена
            if (t->function != NULL) {  // и указатель на функцию корректен
                t->function(t->data);   // выполняем функцию с переданными данными
            }
            free(t);                    // освобождаем память задачи
        }
    }
    return NULL;  // никогда не достигается (для компилятора)
}

// Отправка задачи в пул (вызывается из клиентского кода)
int pool_submit(void (*somefunction)(void* p), void* p) {
    setlocale(LC_ALL, "Russian");  // устанавливаем русскую локаль

    // Проверка корректности указателя на функцию
    if (somefunction == NULL) {
        printf("Ошибка: указатель на функцию равен NULL\n");
        return 1;  // возвращаем код ошибки
    }

    // Выделение памяти под новую задачу
    task* new_task = (task*)malloc(sizeof(task));
    if (new_task == NULL) {  // проверка успешности выделения памяти
        printf("Ошибка: не удалось выделить память для задачи\n");
        return 1;            // возвращаем код ошибки
    }

    // Заполнение полей задачи
    new_task->function = somefunction;  // сохраняем указатель на функцию
    new_task->data = p;                 // сохраняем указатель на данные
    new_task->next = NULL;              // обнуляем указатель на следующую задачу

    // Захват мьютекса перед доступом к очереди
    pthread_mutex_lock(&queue_mutex);

    // Проверка на переполнение очереди
    if (queue_size >= MAX_QUEUE_SIZE) {
        pthread_mutex_unlock(&queue_mutex);  // освобождаем мьютекс
        free(new_task);                      // освобождаем память задачи
        printf("Ошибка: очередь задач переполнена\n");
        return 1;                            // возвращаем код ошибки
    }

    int result = enqueue(new_task);  // добавляем задачу в очередь
    pthread_mutex_unlock(&queue_mutex);  // освобождаем мьютекс

    if (result == 0) {               // если добавление успешно
        // Увеличиваем семафор, уведомляя ожидающий поток о новой задаче
        sem_post(&task_semaphore);
        return 0;                    // успех
    }
    else {
        free(new_task);              // освобождаем память при ошибке
        return 1;                    // возвращаем код ошибки
    }
}

// Инициализация пула потоков (вызывается из клиентского кода)
void pool_init(void) {
    setlocale(LC_ALL, "Russian");  // устанавливаем русскую локаль
    int i;                          // счетчик для цикла

    // Инициализация мьютекса для синхронизации доступа к очереди
    pthread_mutex_init(&queue_mutex, NULL);

    // Инициализация семафора с начальным значением 0 (нет задач)
    sem_init(&task_semaphore, 0, 0);  // 0 - семафор используется только в этом процессе

    // Инициализация состояния очереди
    shutdown_flag = 0;   // флаг завершения сброшен
    queue_size = 0;      // очередь пуста
    queue_head = NULL;   // голова очереди - NULL
    queue_tail = NULL;   // хвост очереди - NULL

    // Создание рабочих потоков
    for (i = 0; i < NUMBER_OF_THREADS; i++) {
        // Создание POSIX потока
        int result = pthread_create(&threads[i],      // указатель на идентификатор потока
                                    NULL,             // атрибуты потока (по умолчанию)
                                    worker,           // функция, которую будет выполнять поток
                                    NULL);            // аргумент функции (не используется)

        if (result != 0) {  // если создание потока не удалось
            printf("Ошибка: не удалось создать поток %d\n", i);
        }
    }
    printf("Пул потоков инициализирован с %d потоками\n", NUMBER_OF_THREADS);
}

// Завершение работы пула потоков (вызывается из клиентского кода)
void pool_shutdown(void) {
    setlocale(LC_ALL, "Russian");  // устанавливаем русскую локаль
    int i;                          // счетчик для цикла

    printf("Остановка пула потоков...\n");

    // Установка флага завершения (потоки увидят его при пробуждении)
    shutdown_flag = 1;

    // Будим все рабочие потоки (отправляем NUMBER_OF_THREADS сигналов)
    for (i = 0; i < NUMBER_OF_THREADS; i++) {
        sem_post(&task_semaphore);  // увеличиваем семафор, пробуждая поток
    }

    // Ожидание завершения всех рабочих потоков
    for (i = 0; i < NUMBER_OF_THREADS; i++) {
        if (threads[i] != 0) {                    // если поток был создан
            pthread_join(threads[i], NULL);       // ждем завершения потока
        }
    }

    // Захват мьютекса для очистки очереди
    pthread_mutex_lock(&queue_mutex);
    
    // Освобождение памяти всех оставшихся задач в очереди
    task* current = queue_head;
    while (current != NULL) {
        task* next = current->next;  // сохраняем указатель на следующую задачу
        
        // Освобождаем данные задачи, если они были выделены динамически
        if (current->data != NULL) {
            free(current->data);      // освобождаем память данных
        }
        free(current);               // освобождаем память самой задачи
        current = next;              // переходим к следующей задаче
    }
    
    // Обнуляем указатели очереди
    queue_head = NULL;   // голова очереди - NULL
    queue_tail = NULL;   // хвост очереди - NULL
    
    pthread_mutex_unlock(&queue_mutex);  // освобождаем мьютекс

    // Уничтожение синхронизационных примитивов
    sem_destroy(&task_semaphore);        // уничтожаем семафор
    pthread_mutex_destroy(&queue_mutex); // уничтожаем мьютекс

    printf("Остановка пула потоков завершена\n");
}