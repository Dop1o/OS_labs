#define _GNU_SOURCE                // для дополнительных функций POSIX
#include <stdio.h>                 // для printf, fprintf, fopen, fread
#include <stdlib.h>                // для exit, malloc, free
#include <string.h>                // для strcpy, memset
#include <locale.h>                // для setlocale (руссификация)

#define PAGE_SIZE 256              // размер страницы в байтах
#define PAGE_TABLE_SIZE 256        // размер таблицы страниц
#define TLB_SIZE 16                // размер буфера ассоциативной трансляции (TLB)
#define PHYSICAL_MEMORY_SIZE 65536 // размер физической памяти (64 КБ)
#define NUM_FRAMES 256             // количество кадров (256 * 256 = 65536)

// Структура для записи в TLB
typedef struct {
    int page_number;   // номер виртуальной страницы
    int frame_number;  // номер физического кадра
    int valid;         // флаг валидности записи
} TLBEntry;

// Глобальные переменные состояния
char physical_memory[PHYSICAL_MEMORY_SIZE];  // физическая память
int page_table[PAGE_TABLE_SIZE];             // таблица страниц
int frame_table[PAGE_TABLE_SIZE];            // таблица кадров (для отслеживания занятых кадров)
TLBEntry tlb[TLB_SIZE];                      // буфер ассоциативной трансляции
int tlb_index = 0;                           // индекс для FIFO в TLB
int next_free_frame = 0;                     // следующий свободный кадр
int tlb_hits = 0;                            // количество попаданий в TLB
int page_faults = 0;                         // количество страничных ошибок
int total_addresses = 0;                     // всего обработанных адресов

// Инициализация таблицы страниц и таблицы кадров
void init_page_table() {
    for (int i = 0; i < PAGE_TABLE_SIZE; i++) {
        page_table[i] = -1;   // -1 означает, что страница не загружена
        frame_table[i] = -1;  // -1 означает, что кадр не используется
    }
}

// Инициализация TLB (буфера ассоциативной трансляции)
void init_tlb() {
    for (int i = 0; i < TLB_SIZE; i++) {
        tlb[i].valid = 0;     // 0 означает, что запись недействительна
    }
}

// Поиск номера кадра в TLB по номеру страницы
int search_tlb(int page_number) {
    for (int i = 0; i < TLB_SIZE; i++) {
        if (tlb[i].valid && tlb[i].page_number == page_number) {
            tlb_hits++;                         // увеличиваем счетчик попаданий
            return tlb[i].frame_number;         // возвращаем номер кадра
        }
    }
    return -1;  // запись не найдена в TLB
}

// Обновление TLB с использованием алгоритма FIFO
void update_tlb(int page_number, int frame_number) {
    tlb[tlb_index].page_number = page_number;   // записываем номер страницы
    tlb[tlb_index].frame_number = frame_number; // записываем номер кадра
    tlb[tlb_index].valid = 1;                   // помечаем запись как действительную
    tlb_index = (tlb_index + 1) % TLB_SIZE;     // двигаем индекс по кругу (FIFO)
}

// Загрузка страницы из файла BACKING_STORE.bin в физическую память
void load_page(int page_number, int frame_number) {
    FILE* backing_store = fopen("BACKING_STORE.bin", "rb");  // открываем файл для чтения
    if (backing_store == NULL) {                              // если файл не открылся
        fprintf(stderr, "Ошибка: не удалось открыть файл BACKING_STORE.bin\n");
        exit(1);                                              // аварийно завершаем программу
    }

    // Перемещаем указатель на нужную страницу
    fseek(backing_store, page_number * PAGE_SIZE, SEEK_SET);
    // Читаем страницу из файла в физическую память
    fread(&physical_memory[frame_number * PAGE_SIZE], 1, PAGE_SIZE, backing_store);
    fclose(backing_store);  // закрываем файл
}

// Выделение нового свободного кадра в физической памяти
int allocate_frame() {
    if (next_free_frame >= NUM_FRAMES) {                     // если нет свободных кадров
        fprintf(stderr, "Ошибка: нет свободных кадров в физической памяти\n");
        exit(1);                                             // аварийно завершаем программу
    }
    return next_free_frame++;  // возвращаем текущий свободный кадр и увеличиваем счетчик
}

// Обработка страничной ошибки (page fault)
int handle_page_fault(int page_number) {
    int frame_number;

    // Проверяем, не загружена ли уже страница в какой-то кадр
    if (frame_table[page_number] != -1) {
        frame_number = frame_table[page_number];  // используем уже занятый кадр
    }
    else {
        // Выделяем новый кадр для страницы
        frame_number = allocate_frame();
        frame_table[page_number] = frame_number;  // запоминаем соответствие страницы и кадра
        load_page(page_number, frame_number);      // загружаем страницу из BACKING_STORE
    }

    // Обновляем таблицу страниц
    page_table[page_number] = frame_number;
    page_faults++;  // увеличиваем счетчик страничных ошибок

    return frame_number;  // возвращаем номер выделенного кадра
}

// Извлечение номера страницы и смещения из логического адреса
void extract_page_and_offset(int logical_address, int* page_number, int* offset) {
    logical_address = logical_address & 0xFFFF;    // обрезаем до 16 бит
    *page_number = (logical_address >> 8) & 0xFF;  // старшие 8 бит - номер страницы
    *offset = logical_address & 0xFF;              // младшие 8 бит - смещение
}

// Трансляция логического адреса в физический
int translate_address(int logical_address) {
    int page_number, offset;
    int frame_number;

    // Разделяем адрес на номер страницы и смещение
    extract_page_and_offset(logical_address, &page_number, &offset);

    // Ищем номер страницы в TLB
    frame_number = search_tlb(page_number);

    if (frame_number == -1) {  // если страница не найдена в TLB
        // Проверяем таблицу страниц
        if (page_table[page_number] == -1) {  // если страница не в памяти
            frame_number = handle_page_fault(page_number);  // обрабатываем страничную ошибку
        }
        else {
            frame_number = page_table[page_number];  // берем номер кадра из таблицы страниц
        }

        // Обновляем TLB после нахождения кадра
        update_tlb(page_number, frame_number);
    }

    // Вычисляем физический адрес: номер кадра * размер страницы + смещение
    return frame_number * PAGE_SIZE + offset;
}

int main(int argc, char* argv[]) {
    setlocale(LC_ALL, "Russian");  // устанавливаем русскую локализацию
    
    // Проверяем аргументы командной строки
    if (argc != 2) {
        fprintf(stderr, "Использование: %s addresses.txt\n", argv[0]);
        return 1;  // завершаем с кодом ошибки
    }

    // Инициализируем все структуры данных
    init_page_table();  // инициализируем таблицу страниц
    init_tlb();         // инициализируем TLB

    // Открываем файл с адресами
    FILE* address_file = fopen(argv[1], "r");
    if (address_file == NULL) {                      // если файл не открылся
        fprintf(stderr, "Ошибка: не удалось открыть файл %s\n", argv[1]);
        return 1;                                    // завершаем с кодом ошибки
    }

    // Читаем адреса из файла и обрабатываем их
    int logical_address;
    while (fscanf(address_file, "%d", &logical_address) != EOF) {  // пока есть адреса
        total_addresses++;  // увеличиваем счетчик обработанных адресов

        // Транслируем логический адрес в физический
        int physical_address = translate_address(logical_address);

        // Читаем значение из физической памяти
        signed char value = physical_memory[physical_address];

        // Выводим результат трансляции
        printf("Virtual address: %d Physical address: %d Value: %d\n",
            logical_address, physical_address, value);
    }

    fclose(address_file);  // закрываем файл с адресами

    // Выводим статистику работы
    printf("\n=== Статистика ===\n");
    printf("Всего адресов: %d\n", total_addresses);
    printf("Страничных ошибок: %d\n", page_faults);
    printf("Частота страничных ошибок: %.2f%%\n", (float)page_faults / total_addresses * 100);
    printf("Попаданий в TLB: %d\n", tlb_hits);
    printf("Частота попаданий в TLB: %.2f%%\n", (float)tlb_hits / total_addresses * 100);

    return 0;  // успешное завершение программы
}