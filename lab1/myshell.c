#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/types.h>
#include <dirent.h>

#define MAX_LINE 1024
#define MAX_ARGS 64 // массив аргументов (должен заканчиваться NULL)
#define MAX_PATH 4096

char shell_path[MAX_PATH];
int batch_mode = 0;
FILE* batch_file = NULL;

// Вывод приглашения с текущим путём
void print_prompt() {
    char cwd[MAX_PATH];
    if (getcwd(cwd, sizeof(cwd))) { // getcwd - получает текущий рабочий каталог
        printf("%s> ", cwd); // Если успешно - выводим путь, иначе - "myshell"
    } else {
        printf("myshell> ");
    }
    fflush(stdout);
}

// Чтение строки из файла или stdin
char* read_line() {
    char* line = malloc(MAX_LINE); // Выделяем память под строку
    FILE* input = batch_mode ? batch_file : stdin; // Выбираем источник ввода
    
    if (!fgets(line, MAX_LINE, input)) { // Читаем строку
        free(line); // Ошибка - освобождаем память
        return NULL;
    }
    // Удаляем символ перевода строки (\n) из конца строки
    line[strcspn(line, "\n")] = '\0'; // strcspn ищет первый символ \n и заменяет его на \0
    return line;
}

// Разбор строки на аргументы
int parse_line(char* line, char** args) {
    int argc = 0;
    char* token = strtok(line, " \t"); // strtok разбивает строку на токены (части) по разделителям " \t"
    
    while (token && argc < MAX_ARGS - 1) {
        args[argc++] = token; // Сохраняем указатель на токен
        token = strtok(NULL, " \t"); // Берём следующий токен
    }
    args[argc] = NULL;
    return argc;
}

// ВНУТРЕННИЕ КОМАНДЫ
// cd - смена каталога
int cmd_cd(char** args) {
    char cwd[MAX_PATH];
    
    if (!args[1]) {
        // Без аргументов - показать текущий каталог
        if (getcwd(cwd, sizeof(cwd))) {
            printf("%s\n", cwd);
        }
        return 1;
    }
    
    if (chdir(args[1]) == 0) { // chdir - системный вызов для смены каталога
        // Обновить переменную PWD
        if (getcwd(cwd, sizeof(cwd))) {
            setenv("PWD", cwd, 1);
        }
    } else {
        perror("cd");
    }
    return 1;
}

// clr - очистка экрана
int cmd_clr() {
    printf("\033[2J\033[1;1H");// \033[2J - очистить экран, \033[1;1H - курсор в верхний левый угол
    fflush(stdout);
    return 1;
}

// dir - содержимое каталога
int cmd_dir(char** args) {
    char* path = args[1] ? args[1] : ".";
    DIR* dir = opendir(path);
    
    if (!dir) {
        perror("dir"); // Ошибка: каталог не существует или нет прав
        return 1;
    }
    
    struct dirent* entry;
    while ((entry = readdir(dir)) != NULL) { // readdir - читает следующую запись из каталога
        // Пропускаем .(текущий каталог) и ..(родительский каталог)
        if (strcmp(entry->d_name, ".") != 0 && strcmp(entry->d_name, "..") != 0) {
            printf("%s\n", entry->d_name);
        }
    }
    
    closedir(dir);
    return 1;
}

// environ - все переменные среды
int cmd_environ() {
    extern char** environ;
    for (char** env = environ; *env; env++) {
        printf("%s\n", *env);
    }
    return 1;
}

// echo - вывод текста
int cmd_echo(char** args) {
    for (int i = 1; args[i]; i++) { // i = 1 - пропускаем саму команду "echo"
        printf("%s%s", args[i], args[i+1] ? " " : ""); // добавляем пробел, если это не последний аргумент
    }
    printf("\n");
    return 1;
}

// help - справка
int cmd_help() {
    printf("\n=== MYSHELL ===\n\n");
    printf("cd - сменить/показать каталог\n");
    printf("clr - очистить экран\n");
    printf("dir - показать содержимое каталога\n");
    printf("environ - показать переменные среды\n");
    printf("echo - вывести текст\n");
    printf("help - показать эту справку\n");
    printf("pause - приостановить работу\n");
    printf("quit - выйти из оболочки\n");
    printf("\nЛюбая другая команда запускается как внешняя программа\n\n");
    return 1;
}

// pause - пауза до нажатия Enter
int cmd_pause() {
    printf("Нажмите Enter...");
    fflush(stdout);
    while (getchar() != '\n');
    return 1;
}

// quit - выход
int cmd_quit() {
    return 0;
}

// ЗАПУСК ВНЕШНИХ ПРОГРАММ
int external_cmd(char** args) {
    pid_t pid = fork(); // fork() - создаёт новый процесс (копию текущего)
    
    if (pid == 0) {
        // Дочерний процесс
        setenv("parent", shell_path, 1);
        execvp(args[0], args); 
        perror("execvp");
        exit(1);
    } 
    else if (pid > 0) {
        // Родитель ждёт завершения
        wait(NULL);
    } 
    else {
        perror("fork");
    }
    
    return 1;
}

// ГЛАВНАЯ ФУНКЦИЯ
int main(int argc, char* argv[]) {
    // Получаем путь к оболочке
    getcwd(shell_path, MAX_PATH);
    strcat(shell_path, "/myshell");
    setenv("shell", shell_path, 1);
    
    // Пакетный режим
    if (argc == 2) {
        batch_file = fopen(argv[1], "r");
        if (!batch_file) {
            fprintf(stderr, "myshell: ошибка открытия %s\n", argv[1]);
            return 1;
        }
        batch_mode = 1;
    }
    
    char* line;
    char* args[MAX_ARGS];
    
    do {
        if (!batch_mode) print_prompt();
        
        line = read_line();
        if (!line) break;
        
        if (parse_line(line, args) > 0) {
            if (strcmp(args[0], "cd") == 0) cmd_cd(args);
            else if (strcmp(args[0], "clr") == 0) cmd_clr();
            else if (strcmp(args[0], "dir") == 0) cmd_dir(args);
            else if (strcmp(args[0], "environ") == 0) cmd_environ();
            else if (strcmp(args[0], "echo") == 0) cmd_echo(args);
            else if (strcmp(args[0], "help") == 0) cmd_help();
            else if (strcmp(args[0], "pause") == 0) cmd_pause();
            else if (strcmp(args[0], "quit") == 0) {
                free(line);
                break;
            }
            else {
                external_cmd(args);
            }
        }
        free(line);
    } while (1);
    
    if (batch_file) fclose(batch_file);
    return 0;
}