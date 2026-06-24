#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <errno.h>

#define BUFFER_SIZE_MB 200
#define INT_SIZE 4
#define K 21 // 4 ГБ / 200 МБ = ~21 чанкf

typedef struct {
    int val;
    int file_idx;
} heapNode;

// Функция сравнения для быстрого qsort в памяти
int compare_ints(const void *a, const void *b) {
    int arg1 = *(const int *)a;
    int arg2 = *(const int *)b;
    if (arg1 < arg2) return -1;
    if (arg1 > arg2) return 1;
    return 0;
}

// 1. Быстрая генерация бинарного файла на 4 ГБ
void create4GBFile(const char *filename) {
    FILE *f = fopen(filename, "wb");
    if (!f) {
        perror("Ошибка создания исходного файла");
        exit(errno);
    }

    srand(time(NULL));

    long long total_bytes = 4ULL * 1024 * 1024 * 1024; 
    long long buffer_bytes = BUFFER_SIZE_MB * 1024 * 1024;
    long long ints_in_buffer = buffer_bytes / INT_SIZE;

    int *buffer = (int *)malloc(buffer_bytes);
    if (!buffer) {
        perror("Не удалось выделить память под буфер генерации");
        fclose(f);
        exit(ENOMEM);
    }

    long long written_bytes = 0;
    printf("[1/3] Генерация бинарного файла 4 ГБ...\n");

    while (written_bytes < total_bytes) {
        for (long long i = 0; i < ints_in_buffer; i++) {
            buffer[i] = (rand() << 16) ^ rand(); // Заполняем честные 32 бита
        }
        fwrite(buffer, INT_SIZE, ints_in_buffer, f);
        written_bytes += buffer_bytes;
        printf("Записано: %lld / 4096 МБ\n", written_bytes / (1024 * 1024));
    }

    free(buffer);
    fclose(f);
    printf("Исходный файл готов.\n\n");
}

// 2. Разделение и бинарная сортировка чанков по 200 МБ
int sortChunks(const char *input_filename) {
    FILE *fptr = fopen(input_filename, "rb");
    if (!fptr) {
        perror("Ошибка открытия исходного файла для сортировки");
        exit(errno);
    }

    long long buffer_bytes = BUFFER_SIZE_MB * 1024 * 1024;
    long long ints_in_buffer = buffer_bytes / INT_SIZE;

    int *buffer = (int *)malloc(buffer_bytes);
    if (!buffer) {
        perror("Не удалось выделить 200 МБ для буфера сортировки");
        fclose(fptr);
        exit(ENOMEM);
    }

    size_t elements_read;
    int chunk_index = 0;

    printf("[2/3] Чтение и сортировка чанков по 200 МБ...\n");

    while ((elements_read = fread(buffer, INT_SIZE, ints_in_buffer, fptr)) > 0) {
        // Сортируем 200 МБ прямо в ОЗУ
        qsort(buffer, elements_read, INT_SIZE, compare_ints);

        // Пишем в бинарный временный файл
        char temp_filename[32];
        sprintf(temp_filename, "chunk_%d.bin", chunk_index);
        
        FILE *temp_output = fopen(temp_filename, "wb");
        if (!temp_output) {
            perror("Ошибка создания временного файла");
            free(buffer);
            fclose(fptr);
            exit(errno);
        }

        fwrite(buffer, INT_SIZE, elements_read, temp_output);
        fclose(temp_output);
        
        printf("Создан отсортированный файл: %s\n", temp_filename);
        chunk_index++;
    }

    free(buffer);
    fclose(fptr);
    printf("Этап разделения завершен. Создано чанков: %d\n\n", chunk_index);
    return chunk_index; 
}

// Восстановление свойств Min-Heap
void siftDown(heapNode heap[], int size, int i) {
    int smallest = i;
    int left = 2 * i + 1;
    int right = 2 * i + 2;

    if (left < size && heap[left].val < heap[smallest].val) {
        smallest = left;
    }
    if (right < size && heap[right].val < heap[smallest].val) {
        smallest = right;
    }

    if (smallest != i) {
        heapNode tmpNode = heap[i];
        heap[i] = heap[smallest];
        heap[smallest] = tmpNode;

        siftDown(heap, size, smallest);
    }
}

void buildMinHeap(heapNode heap[], int size) {
    for (int i = (size / 2) - 1; i >= 0; i--) {
        siftDown(heap, size, i);
    }
}

// 3. Многопутевое бинарное слияние (K-way Merge)
void mergeFiles(int k, const char *output_filename) {
    printf("[3/3] Начало финального слияния %d файлов через Min-Heap...\n", k);
    
    FILE **chunks = (FILE **)malloc(k * sizeof(FILE *));
    for (int i = 0; i < k; i++) {
        char filename[32];
        sprintf(filename, "chunk_%d.bin", i);
        chunks[i] = fopen(filename, "rb");
        if (!chunks[i]) {
            perror("Не удалось открыть временный чанк");
            exit(1);
        }
    }

    // ВАЖНО: открываем итоговый файл ОДИН раз ПЕРЕД циклом
    FILE *file_out = fopen(output_filename, "wb");
    if (!file_out) {
        perror("Не удалось создать финальный файл");
        exit(1);
    }

    heapNode *heap = (heapNode *)malloc(k * sizeof(heapNode));
    int heap_size = 0;

    // Загружаем в кучу по первому Int32 числу из каждого файла
    for (int i = 0; i < k; i++) {
        int val;
        if (fread(&val, INT_SIZE, 1, chunks[i]) == 1) {
            heap[heap_size].val = val;
            heap[heap_size].file_idx = i;
            heap_size++;
        }
    }

    buildMinHeap(heap, heap_size);

    // Основной цикл слияния миллиарда чисел
    while (heap_size > 0) {
        heapNode root = heap[0];

        // Записываем сырой Int32 в финальный файл
        fwrite(&root.val, INT_SIZE, 1, file_out);

        int next_val;
        // Дочитываем следующие 4 байта из того же файла
        if (fread(&next_val, INT_SIZE, 1, chunks[root.file_idx]) == 1) {
            heap[0].val = next_val;
            heap[0].file_idx = root.file_idx;
        } else {
            // Если файл пуст, убираем его из кучи
            heap[0] = heap[heap_size - 1];
            heap_size--;
        }

        if (heap_size > 0) {
            siftDown(heap, heap_size, 0);
        }
    }

    // Закрываем потоки и очищаем жесткий диск от временных 4 ГБ файлов
    fclose(file_out);
    for (int i = 0; i < k; i++) {
        fclose(chunks[i]);
        char filename[32];
        sprintf(filename, "chunk_%d.bin", i);
        remove(filename); 
    }

    free(chunks);
    free(heap);
    printf("Слияние завершено! Итоговый отсортированный файл: %s\n", output_filename);
}

// Единая точка запуска всей системы
void execute() {
    const char *source_bin = "huge_ints_c.bin";
    const char *sorted_bin = "sorted_huge_ints.bin";

    // Шаг 1: Создаем тестовые 4 ГБ
    create4GBFile(source_bin);

    // Шаг 2: Режем на куски по 200 МБ и сортируем их
    int total_chunks = sortChunks(source_bin);

    // Шаг 3: Сливаем все чанки обратно через кучу в единый файл
    mergeFiles(total_chunks, sorted_bin);

    printf("\n[УСПЕХ] Задача выполнена в рамках лимита памяти 200 МБ.\n");
}

int main() {
    execute();
    return 0;
}