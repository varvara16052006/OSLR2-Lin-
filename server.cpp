#include <iostream>
#include <string>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <stdlib.h>
#include <fcntl.h>
#include <cstring>
#include <limits>  

using namespace std;
void *addr=nullptr;
int fd=-1;
bool mapped=false;
size_t map_size=0;
char filename[256]={0};

void CreateNew() {
    if(mapped) {
        cout << "Проецирование уже выполнено для файла: " << filename << endl;
        return;
    }
    
    cout << "Введите имя файла для создания (на английском с расширением): ";
    cin >> filename;
    
    if(strlen(filename) == 0) {
        cout << "Имя файла не может быть пустым" << endl;
        return;
    }
    
    size_t user_size = 0;
    cout << "Введите размер выделяемой памяти (в байтах): ";
    cin >> user_size;
    cin.ignore(numeric_limits<streamsize>::max(), '\n');
    
    if(user_size == 0) {
        cout << "Размер не может быть 0. Используется размер по умолчанию (4096 байт)" << endl;
        user_size = 4096;
    }
    
    const size_t MAX_SIZE = 100 * 1024 * 1024; // 100 МБ максимум
    if(user_size > MAX_SIZE) {
        cout << "Запрошенный размер (" << user_size << " байт) превышает лимит в " 
             << MAX_SIZE << " байт. Используется максимальный размер." << endl;
        user_size = MAX_SIZE;
    }
    
    long page_size = sysconf(_SC_PAGESIZE);
    size_t aligned_size = ((user_size + page_size - 1) / page_size) * page_size;
    
    if(aligned_size != user_size) {
        cout << "Размер выровнен до размера страницы: " << aligned_size << " байт" << endl;
    }
    
    if(access(filename, F_OK) == 0) {
        char answer;
        cout << "Файл '" << filename << "' уже существует. Перезаписать? (y/n): ";
        cin >> answer;
        if(answer != 'y' && answer != 'Y') {
            cout << "Операция отменена." << endl;
            return;
        }
        if(unlink(filename) != 0) {
            perror("unlink");
            return;
        }
    }
    
    fd = open(filename, O_RDWR | O_CREAT, S_IRUSR | S_IWUSR);
    if(fd == -1) {
        perror("open");
        return;
    }
    
    if(ftruncate(fd, aligned_size) != 0) {
        perror("ftruncate");
        close(fd);
        fd = -1;
        return;
    }
    
    map_size = aligned_size;
    addr = mmap(NULL, map_size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if(addr == MAP_FAILED) {
        perror("mmap");
        close(fd);
        fd = -1;
        return;
    }
    
    memset(addr, 0, map_size);
    
    cout << "Успешное выполнение проецирования" << endl;
    cout << "Выделено памяти: " << map_size << " байт (" 
         << (map_size / 1024.0) << " КБ)" << endl;
    mapped = true;
}

void WriteData() {
    if(!mapped || addr == NULL || addr == MAP_FAILED) {
        cout << "Проецирование ещё не выполнено. Выполните проецирование перед записью данных!" << endl;
        return;
    }
    
    char* str = new char[map_size];
    
    cout << "Введите данные для записи (не более " << (map_size - 1) << " байт): ";
    cin.clear();
    cin.ignore(numeric_limits<streamsize>::max(), '\n');
    cin.getline(str, map_size);
    
    size_t data_len = strlen(str);
    if(data_len == 0) {
        cout << "Пустая строка. Данные не записаны." << endl;
        delete[] str;
        return;
    }
    
    if(data_len >= map_size) {
        cout << "Данные превышают размер отображения" << endl;
        delete[] str;
        return;
    }

    memset(addr, 0, map_size);
    strncpy((char*)addr, str, map_size - 1);
    ((char*)addr)[map_size - 1] = '\0';
    
    cout << "Данные успешно записаны в память (" << data_len << " байт)" << endl;
    
    if(msync(addr, map_size, MS_SYNC) == -1) {
        perror("msync");
    }
    
    delete[] str;

    FILE* flag = fopen("ready.flag", "w");
    if(flag) {
        fprintf(flag, "ready");
        fclose(flag);
        cout << "Флаг готовности установлен, ожидание клиента..." << endl;
    }
    
    int wait_count = 0;
    while(access("done.flag", F_OK) != 0) {
        usleep(100000);
        wait_count++;
        if(wait_count > 3000) {
            cout << "Таймаут: клиент не прочитал данные" << endl;
            unlink("ready.flag");
            return;
        }
    }
    
    cout << "Данные прочитаны клиентом" << endl;
    cin.get();
    unlink("ready.flag");
    unlink("done.flag");
}

void Finish() {
    if(mapped) {
        if(munmap(addr, map_size) == -1) {
            cout << "Ошибка отмены проецирования" << endl;
        } else {
            cout << "Проецирование отменено" << endl;
        }
        
        if(fd != -1) {
            close(fd);
            fd = -1;
        }
        
        mapped = false;
        addr = NULL;
        if(unlink(filename) == 0) cout << "Файл " << filename << " удалён" << endl;
        
    }
    
    cout << "Работа сервера завершена" << endl;
    cout << "Press Enter to exit" << endl;
    cin.ignore();
    cin.get();
    exit(0);
}


int main() {
    cout << "╔══════════════════════════════════════════════════╗" << endl;
    cout << "║     Лабораторная работа №2, задание 2.1          ║" << endl;
    cout << "╚══════════════════════════════════════════════════╝" << endl;
    
    while(true) {
        cout << "\n--- Меню сервера ---" << endl;
        cout << "Текущий адрес: "<< addr<<endl;
        cout << "Текущий файл: "<<filename<<endl;
        cout << "1. Выполнить проецирование" << endl;
        cout << "2. Записать данные" << endl;
        cout << "3. Завершить работу" << endl;
        cout << "Выберите пункт: ";
        
        int ans;
        cin >> ans;
        
        switch(ans) {
            case 1:
                CreateNew();
                break;
            case 2:
                WriteData();
                break;
            case 3:
                Finish();
                break;
            default:
                cout << "Неверный выбор. Попробуйте снова." << endl;
        }
    }
    return 0;
}