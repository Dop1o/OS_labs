#define _GNU_SOURCE          // для дополнительных функций POSIX
#include <stdio.h>           // для printf, fopen, fgets, sscanf
#include <stdlib.h>          // для exit, atoi
#include <string.h>          // для strcpy, strcspn
#include <locale.h>          // для setlocale (руссификация)
#include <unistd.h>          // для getchar (Linux)

#define QUANTUM 10           // размер кванта времени для RR (10 мс)
#define MAX_TASKS 100        // максимальное количество задач

// Структура, описывающая одну задачу
typedef struct {
    char name[10];           // имя задачи (например, "P1", "P2")
    int priority;            // приоритет (чем больше, тем выше)
    int burst;               // полное время выполнения задачи
    int remaining;           // оставшееся время выполнения
    int start_time;          // время начала выполнения
    int finish_time;         // время завершения выполнения
    int active;              // флаг: 1 - задача активна, 0 - завершена
} Task;

Task tasks[MAX_TASKS];       // массив для хранения всех задач
int task_count = 0;          // количество загруженных задач
int current_time = 0;        // текущее системное время

// Функция добавления новой задачи в массив
void add_task(char* name, int priority, int burst) {
    if (task_count >= MAX_TASKS) return;  // если массив заполнен - выход

    Task* t = &tasks[task_count++];       // берем указатель на новый элемент

    strcpy(t->name, name);               // копируем имя задачи

    t->priority = priority;              // устанавливаем приоритет
    t->burst = burst;                    // устанавливаем время выполнения
    t->remaining = burst;                // оставшееся время = полному
    t->start_time = -1;                  // -1 значит еще не запускалась
    t->finish_time = 0;                  // время завершения пока 0
    t->active = 1;                       // задача активна
}

// Функция выполнения задачи в течение определенного кванта времени
void run_task(int index, int slice) {
    Task* t = &tasks[index];             // получаем указатель на задачу

    printf("Запуск задачи %s (приор %d) на %d мс (осталось %d)\n",
        t->name, t->priority, slice, t->remaining);

    if (t->start_time == -1)             // если задача еще не запускалась
        t->start_time = current_time;    // фиксируем время старта

    t->remaining -= slice;               // уменьшаем оставшееся время
    current_time += slice;               // увеличиваем текущее время

    if (t->remaining <= 0) {             // если задача завершилась
        t->finish_time = current_time;   // запоминаем время завершения
        t->active = 0;                   // помечаем как неактивную
        printf("--> Задача %s завершилась!\n", t->name);
    }
}

// Алгоритм FCFS (First Come First Served) - первый пришел, первый обслужен
int find_task_fcfs() {
    for (int i = 0; i < task_count; i++)   // перебираем все задачи
        if (tasks[i].active) return i;     // возвращаем первую активную
    return -1;                             // если активных нет - возвращаем -1
}

// Алгоритм SJF (Shortest Job First) - сначала выполняем самую короткую задачу
int find_task_sjf() {
    int best = -1;                         // индекс лучшей (самой короткой) задачи

    for (int i = 0; i < task_count; i++) {
        if (!tasks[i].active) continue;    // пропускаем завершенные задачи

        if (best == -1 || tasks[i].burst < tasks[best].burst)
            best = i;                      // запоминаем более короткую задачу
    }
    return best;                           // возвращаем индекс самой короткой
}

// Алгоритм Priority - выбираем задачу с наивысшим приоритетом
int find_task_priority() {
    int best = -1;                         // индекс задачи с max приоритетом

    for (int i = 0; i < task_count; i++) {
        if (!tasks[i].active) continue;    // пропускаем завершенные

        if (best == -1 || tasks[i].priority > tasks[best].priority)
            best = i;                      // запоминаем задачу с большим приоритетом
    }
    return best;                           // возвращаем индекс самой приоритетной
}

// Алгоритм Round Robin - циклическое выполнение с квантом времени
int find_task_rr(int last) {
    if (task_count == 0) return -1;        // если задач нет - выходим

    for (int i = last + 1; i < task_count; i++)  // ищем после последней
        if (tasks[i].active) return i;           // нашли активную - возвращаем

    for (int i = 0; i <= last; i++)        // ищем с начала до последней
        if (tasks[i].active) return i;     // нашли активную - возвращаем

    return -1;                             // активных задач не найдено
}

// Алгоритм Priority RR - сначала задачи с высшим приоритетом, внутри них RR
int find_task_priority_rr(int last) {
    int max_priority = -1;                 // максимальный приоритет среди активных

    for (int i = 0; i < task_count; i++) { // ищем максимальный приоритет
        if (tasks[i].active && tasks[i].priority > max_priority)
            max_priority = tasks[i].priority;
    }

    if (max_priority == -1) return -1;     // нет активных задач

    for (int i = last + 1; i < task_count; i++)  // ищем после последней
        if (tasks[i].active && tasks[i].priority == max_priority)
            return i;                             // нашли - возвращаем

    for (int i = 0; i <= last; i++)        // ищем с начала до последней
        if (tasks[i].active && tasks[i].priority == max_priority)
            return i;                             // нашли - возвращаем

    return -1;                             // не нашли подходящих задач
}

// Функция чтения задач из файла schedule.txt
void read_tasks() {
    FILE* f = fopen("schedule.txt", "r");  // открываем файл для чтения
    if (!f) {                               // если файл не открылся
        printf("Ошибка: файл schedule.txt не найден!\n");
        exit(1);                            // аварийно завершаем программу
    }

    char line[100], name[10];               // буфер для строки и имени
    int priority, burst;                    // приоритет и время выполнения

    printf("Загружены задачи из файла schedule.txt:\n");
    printf("----------------------------------------\n");

    while (fgets(line, sizeof(line), f)) {  // читаем файл построчно
        line[strcspn(line, "\r\n")] = 0;    // удаляем символы \r и \n в конце

        if (strlen(line) > 0 && sscanf(line, "%[^,], %d, %d", name, &priority, &burst) == 3) {
            add_task(name, priority, burst); // добавляем задачу в массив
            printf("  %s\n", line);          // выводим строку для информации
        }
    }
    printf("\nВсего задач: %d\n", task_count);  // выводим количество загруженных задач
    fclose(f);                                 // закрываем файл
}

// Функция сброса состояния задач для нового запуска
void reset_tasks() {
    for (int i = 0; i < task_count; i++) {
        tasks[i].remaining = tasks[i].burst;   // восстанавливаем оставшееся время
        tasks[i].start_time = -1;              // сбрасываем время старта
        tasks[i].finish_time = 0;              // сбрасываем время завершения
        tasks[i].active = 1;                   // все задачи снова активны
    }
    current_time = 0;                          // обнуляем текущее время
}

// Функция планирования - основная логика работы алгоритмов
void schedule(int algo) {
    char* algos[] = { "", "FCFS", "SJF", "PRIORITY", "ROUND ROBIN", "PRIORITY RR" };

    printf("\n========================================\n");
    printf("Планировщик: %s\n", algos[algo]);     // выводим название алгоритма
    printf("========================================\n\n");

    int completed = 0;          // счетчик завершенных задач
    int last_task = -1;         // индекс последней запущенной задачи (для RR)
    int safety = 0;             // счетчик для защиты от бесконечного цикла

    while (completed < task_count && safety++ < 10000) {  // пока не завершим все задачи
        int task = -1;           // индекс выбранной задачи

        switch (algo) {          // выбираем задачу согласно алгоритму
        case 1: task = find_task_fcfs(); break;
        case 2: task = find_task_sjf(); break;
        case 3: task = find_task_priority(); break;
        case 4: task = find_task_rr(last_task); break;
        case 5: task = find_task_priority_rr(last_task); break;
        }

        if (task == -1) break;   // если задача не найдена - выходим

        if (algo >= 4) {         // для алгоритмов с квантованием времени (RR и Priority RR)
            int slice = (tasks[task].remaining < QUANTUM) ? tasks[task].remaining : QUANTUM;
            run_task(task, slice);            // выполняем задачу на квант времени
            last_task = task;                 // запоминаем последнюю выполненную
            if (!tasks[task].active) completed++;  // если завершилась - увеличиваем счетчик
        }
        else {                   // для алгоритмов без квантования (FCFS, SJF, Priority)
            run_task(task, tasks[task].remaining);  // выполняем задачу до конца
            tasks[task].active = 0;                  // помечаем как завершенную
            completed++;                             // увеличиваем счетчик
        }
    }

    printf("\nОбщее время: %d мс\n", current_time);   // выводим общее время выполнения
}

int main() {
    setlocale(LC_ALL, "Russian");          // устанавливаем русскую локализацию
    
    read_tasks();                           // загружаем задачи из файла

    printf("\n----------------------------------------\n");
    printf("Выберите алгоритм:\n");
    printf("1 - FCFS (первый пришел - первый обслужен)\n");
    printf("2 - SJF (самая короткая задача первой)\n");
    printf("3 - Priority (по приоритету)\n");
    printf("4 - Round Robin (циклический, квант = 10 мс)\n");
    printf("5 - Priority RR (приоритетный циклический)\n");
    printf("Ваш выбор: ");

    char input[10];                          // буфер для ввода
    fgets(input, sizeof(input), stdin);     // читаем строку от пользователя
    int algo = atoi(input);                 // преобразуем в число

    if (algo >= 1 && algo <= 5) {           // если выбор корректный
        reset_tasks();                       // сбрасываем состояние задач
        schedule(algo);                      // запускаем планировщик
    }
    else {
        printf("Неверный выбор!\n");         // сообщение об ошибке
    }

    printf("\nПрограмма завершена. Нажмите Enter...");
    getchar();                               // ждем нажатия Enter
    return 0;                                // успешное завершение
}