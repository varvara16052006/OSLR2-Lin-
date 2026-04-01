#include <iostream>
#include <string>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <stdlib.h>
#include <cstring>
#include <fcntl.h>

using namespace std;
void *addr=nullptr;
int fd=-1;
bool mapped=false;
size_t map_size=0;
char filename[256]={0};

void OpenFile(){
    if(mapped){
        cout << "Проецирование уже выполнено"<<endl;
        return;
    }
    if(fd != -1) {
        close(fd);
        fd = -1;
    }

    cout << "Введите имя файла для открытия(на английском с расширением): ";
    cin >> filename;
    if(access(filename, F_OK) != 0) {
        cout << "Файл '" << filename << "' не существует!" << endl;
        return;
    }
   
    fd = open(filename, O_RDWR, S_IRUSR|S_IWUSR);
    if(fd ==-1){
        cout << "Ошибка открытия/создания файла"<<endl;
        return;

    }
    struct stat st;
    if(fstat(fd, &st)==-1){
        cout << "Ошибка получения размера файла" << endl;
        close(fd);
        fd = -1;
        return;
    }

    map_size = st.st_size;

    if(map_size == 0) {
        cout << "Файл пуст. Возможно, сервер ещё не записал данные." << endl;
        close(fd);
        fd = -1;
        return;
    }
     long page_size = sysconf(_SC_PAGESIZE);
    if(map_size % page_size != 0) {
        cout << "Предупреждение: размер файла не выровнен на границу страницы" << endl;
    }

    addr = mmap(NULL, map_size, PROT_READ, MAP_SHARED, fd, 0);
    if(addr==MAP_FAILED){
        cout <<"Ошибка проецирования"<<endl;
        close(fd);
        fd= -1;
        return;
    }else{
        cout <<"Успешное выполнение проецирования"<<endl;
        cout << "Размер отображения: " << map_size << " байт" << endl;
        mapped = true;
    }        
}

void ReadData(){
    
    if(!mapped || addr == NULL || addr == MAP_FAILED){
        cout<<"Проецирование ещё не выполнено. Выполните проецирование перед чтением данных!"<<endl;
        return;
    }
    
    int wait_count = 0;
    while(access("ready.flag", F_OK) != 0) {
        usleep(100000);
        wait_count++;
        if(wait_count > 3000) {
            cout << "Таймаут: сервер не записал данные" << endl;
            return;
        }
    }
    
    const char* data = (const char*)addr;
    size_t len = strnlen(data, map_size);
    
    if(len < map_size) {
        cout << "Полученные данные: " << data << endl;
    } else {
        cout << "Данные (первые " << map_size << " байт): ";
        cout.write(data, map_size);
        cout << endl;
    }
    FILE *flag =fopen( "done.flag", "w");
     if(flag) {
        fclose(flag);
        cout << "Сигнал о прочтении отправлен серверу" << endl;
    }

}

void Finish(){
    if(mapped){
        if(munmap(addr, map_size)==-1){
            cout << "Ошибка отмены проецирования"<<endl;

        }else{
            cout << "Проецирование отменено" << endl;
        }
        if(fd!=-1){
            close(fd);
            fd = -1;
        }
        mapped = false;
        addr = NULL;
        map_size = 0;

    }
    cout << "Работа клиента завершена" << endl;
    cout << "Press Enter to exit"<<endl;        
    cin.ignore();
    cin.get();
    exit(0);
}

int main() {
    cout << "╔══════════════════════════════════════════════════╗" << endl;
    cout << "║     Лабораторная работа №2, задание 2.2          ║" << endl;
    cout << "╚══════════════════════════════════════════════════╝" << endl;
    while(true) {
        cout << "\n--- Меню клиента ---" << endl;
        cout << "Текущий адрес: "<< addr<<endl;
        cout << "Текущий файл: "<<filename<<endl;
        cout << "1. Выполнить проецирование" << endl;
        cout << "2. Прочитать данные" << endl;
        cout << "3. Завершить работу" << endl;
        cout << "Выберите пункт: ";
        
        int ans;
        cin >> ans;
        
        switch(ans) {
            case 1:
                OpenFile();
                break;
            case 2:
                ReadData();
                break;
            case 3:
                Finish();
                break;
            default:
                cout << "Неверный выбор. Попробуйте снова." << endl;
        }
    }
}