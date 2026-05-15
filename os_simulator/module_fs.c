/**
 * module_fs.c - 文件系统模块
 * 实现：虚拟磁盘 + 位示图管理 + 树形目录 + 文件CRUD + 持久化
 *
 * 融合设计：每个进程的PCB中记录工作目录（workdir），
 * 文件操作通过进程的工作目录上下文执行，体现进程生命周期
 */

#include "os_simulator.h"

/*=============================================
 *  虚拟磁盘数据结构（内存模拟）
 * ============================================*/

#define VIRTUAL_BLOCK_SIZE 512

typedef struct VirtualBlock {
    unsigned char data[VIRTUAL_BLOCK_SIZE];
    int used;
    int file_id;
} VirtualBlock;

static VirtualBlock virtual_disk[MAX_DISK_BLOCKS];
static FCB file_table[MAX_DISK_BLOCKS / 4]; // 最多256个文件
static int file_count = 0;
static int initialized = 0;

/*=============================================
 *  位示图操作
 * ============================================*/

void bitmap_set(BitMap* bm, int block_id, int used) {
    if (block_id < 0 || block_id >= bm->total_blocks) return;
    int byte = block_id / 8;
    int bit = block_id % 8;
    if (used) {
        bm->bits[byte] |= (1 << bit);
        bm->free_blocks--;
        bm->used_blocks++;
    } else {
        bm->bits[byte] &= ~(1 << bit);
        bm->free_blocks++;
        bm->used_blocks--;
    }
}

int bitmap_find_free(BitMap* bm) {
    for (int i = 0; i < bm->total_blocks; i++) {
        int byte = i / 8;
        int bit = i % 8;
        if ((bm->bits[byte] & (1 << bit)) == 0) {
            return i;
        }
    }
    return -1; // 没有空闲块
}

/*=============================================
 *  文件系统初始化
 * ============================================*/

void init_filesystem(SystemControl* sys) {
    if (initialized) {
        printf("  \033[1;33m[文件系统] 已有初始化数据，跳过\033[0m\n");
        return;
    }

    // 初始化位示图
    sys->disk_bitmap.total_blocks = MAX_DISK_BLOCKS;
    sys->disk_bitmap.free_blocks = MAX_DISK_BLOCKS;
    sys->disk_bitmap.used_blocks = 0;
    memset(sys->disk_bitmap.bits, 0, sizeof(sys->disk_bitmap.bits));

    // 分配根目录块（块0）
    bitmap_set(&sys->disk_bitmap, 0, 1);
    memset(&file_table[0], 0, sizeof(FCB));
    strcpy(file_table[0].name, "/");
    strcpy(file_table[0].path, "/");
    file_table[0].type = 1; // 目录
    file_table[0].size = 0;
    file_table[0].start_block = 0;
    file_table[0].parent_block = 0;
    file_count = 1;

    // 初始化虚拟磁盘块
    for (int i = 0; i < MAX_DISK_BLOCKS; i++) {
        virtual_disk[i].used = 0;
        virtual_disk[i].file_id = -1;
        memset(virtual_disk[i].data, 0, VIRTUAL_BLOCK_SIZE);
    }

    // 初始化根目录块
    virtual_disk[0].used = 1;
    memset(virtual_disk[0].data, 0, VIRTUAL_BLOCK_SIZE);

    strcpy(sys->current_path, "/");
    initialized = 1;

    printf("  \033[1;35m[文件系统] 虚拟磁盘初始化完成！\033[0m\n");
    printf("  磁盘总块数: %d  每块 %d 字节\n", MAX_DISK_BLOCKS, DISK_BLOCK_SIZE);
    printf("  位示图: %d bit  总容量 %.2f KB\n",
           MAX_DISK_BLOCKS, MAX_DISK_BLOCKS * DISK_BLOCK_SIZE / 1024.0);
}

/*=============================================
 *  位示图可视化
 * ============================================*/

void print_bitmap_status(SystemControl* sys) {
    printf("\n");
    printf("  \033[1;35m═══════════════════════════════════════════\033[0m\n");
    printf("  \033[1;35m       位示图 (BitMap) 磁盘状态\033[0m\n");
    printf("  \033[1;35m═══════════════════════════════════════════\033[0m\n\n");

    BitMap* bm = &sys->disk_bitmap;
    printf("  \033[1;97m总计: %d 块  \033[1;32m空闲: %d 块\033[0m  \033[1;31m已用: %d 块\033[0m  使用率: %.1f%%\n\n",
           bm->total_blocks, bm->free_blocks, bm->used_blocks,
           bm->used_blocks * 100.0 / bm->total_blocks);

    // 打印位示图（每行32块）
    printf("  \033[1;90m位示图 (1=已占用, 0=空闲):\033[0m\n\n  ");
    for (int i = 0; i < bm->total_blocks; i++) {
        int byte = i / 8;
        int bit = i % 8;
        int used = (bm->bits[byte] & (1 << bit)) ? 1 : 0;
        if (used) printf("\033[1;31m1\033[0m");
        else printf("\033[1;32m0\033[0m");
        if ((i + 1) % 64 == 0) printf("\n  ");
        else if ((i + 1) % 8 == 0) printf(" ");
    }
    printf("\n  \033[1;90m(每空格=8块, 每行=64块)\033[0m\n");

    // 文件占用情况
    printf("\n  \033[1;97m已分配文件/目录:\033[0m\n");
    printf("  \033[1;90m%-4s %-12s %-6s %-8s %-10s %-6s\033[0m\n",
           "序号", "名称", "类型", "大小", "起始块", "占用块");
    printf("  \033[1;90m------------------------------------------------\033[0m\n");
    for (int i = 0; i < file_count; i++) {
        const char* type_str = file_table[i].type == 1 ? "目录" : "文件";
        printf("  \033[1;97m%-4d\033[0m %-12s %-6s %-8d %-10d %-6d\n",
               i, file_table[i].name, type_str,
               file_table[i].size, file_table[i].start_block,
               file_table[i].blocks_count);
    }
    pause_screen();
}

/*=============================================
 *  目录操作
 * ============================================*/

void list_directory(SystemControl* sys, const char* path) {
    (void)sys; // 预留参数
    printf("\n  \033[1;35m--- 目录列表: %s ---\033[0m\n\n", path);

    int found = 0;
    int parent_id = -1;
    for (int i = 0; i < file_count; i++) {
        if (file_table[i].type == 1 && strcmp(file_table[i].path, path) == 0) {
            parent_id = i;
            break;
        }
    }

    if (parent_id < 0) {
        printf("  \033[1;31m[错误] 目录不存在: %s\033[0m\n", path);
        pause_screen();
        return;
    }

    int items = 0;
    for (int i = 0; i < file_count; i++) {
        if (file_table[i].parent_block == parent_id) {
            items++;
            const char* type_str = file_table[i].type == 1 ? "\033[1;34m[DIR]\033[0m" : "\033[1;33m[FILE]\033[0m";
            char size_str[32];
            if (file_table[i].type == 1) strcpy(size_str, "-");
            else sprintf(size_str, "%d B", file_table[i].size);
            printf("  %s  \033[1;97m%-16s\033[0m %s\n", type_str, file_table[i].name, size_str);
            found = 1;
        }
    }

    if (!found) printf("  \033[1;90m(空目录)\033[0m\n");
    printf("\n  共 %d 个项目\n", items);
    pause_screen();
}

/*=============================================
 *  创建文件
 * ============================================*/

void create_file(SystemControl* sys, const char* path, int size) {
    if (!initialized) { printf("  \033[1;31m请先初始化文件系统！\033[0m\n"); pause_screen(); return; }

    if (file_count >= MAX_DISK_BLOCKS / 4) {
        printf("  \033[1;31m[错误] 文件数量已达上限！\033[0m\n");
        pause_screen();
        return;
    }

    // 从路径提取文件名
    char name[MAX_FILE_NAME];
    char dir_path[128];
    strcpy(dir_path, "/");
    strcpy(name, path);

    char* last_slash = strrchr(name, '/');
    if (last_slash && last_slash != name) {
        *last_slash = 0;
        strcpy(name, last_slash + 1);
        if (strlen(name) == 0) strcpy(name, path);
    }

    // 分配数据块
    int blocks_needed = (size + DISK_BLOCK_SIZE - 1) / DISK_BLOCK_SIZE;
    if (blocks_needed < 1) blocks_needed = 1;

    int blocks[MAX_DISK_BLOCKS];
    int allocated = 0;
    for (int i = 0; i < blocks_needed; i++) {
        int block_id = bitmap_find_free(&sys->disk_bitmap);
        if (block_id < 0) {
            printf("  \033[1;31m[错误] 磁盘空间不足！\033[0m\n");
            pause_screen();
            return;
        }
        bitmap_set(&sys->disk_bitmap, block_id, 1);
        blocks[allocated++] = block_id;
        virtual_disk[block_id].used = 1;
        virtual_disk[block_id].file_id = file_count;
    }

    // 创建FCB
    FCB* f = &file_table[file_count];
    memset(f, 0, sizeof(FCB));
    strcpy(f->name, name);
    sprintf(f->path, "%s/%s", dir_path, name);
    f->size = size;
    f->start_block = blocks[0];
    f->type = 0; // 文件
    f->blocks_count = allocated;
    f->parent_block = 0;
    f->create_time = time(NULL);
    f->modify_time = time(NULL);

    file_count++;

    printf("\n  \033[1;32m[成功] 文件已创建！\033[0m\n");
    printf("  文件名: %s\n", name);
    printf("  大小: %d 字节\n", size);
    printf("  占用块数: %d\n", allocated);
    printf("  起始块: %d\n", blocks[0]);
    pause_screen();
}

/*=============================================
 *  创建目录
 * ============================================*/

void create_directory(SystemControl* sys, const char* path) {
    if (!initialized) { printf("  \033[1;31m请先初始化文件系统！\033[0m\n"); pause_screen(); return; }

    char name[MAX_FILE_NAME];
    strcpy(name, path);

    int block_id = bitmap_find_free(&sys->disk_bitmap);
    if (block_id < 0) {
        printf("  \033[1;31m[错误] 磁盘空间不足！\033[0m\n");
        pause_screen();
        return;
    }
    bitmap_set(&sys->disk_bitmap, block_id, 1);

    FCB* d = &file_table[file_count];
    memset(d, 0, sizeof(FCB));
    strcpy(d->name, name);
    sprintf(d->path, "/%s", name);
    d->type = 1;
    d->size = 0;
    d->start_block = block_id;
    d->parent_block = 0;
    d->create_time = time(NULL);
    file_count++;

    printf("  \033[1;32m[成功] 目录已创建: /%s\033[0m\n", name);
    pause_screen();
}

/*=============================================
 *  删除文件
 * ============================================*/

void delete_file(SystemControl* sys, const char* path) {
    if (!initialized) { printf("  \033[1;31m请先初始化文件系统！\033[0m\n"); pause_screen(); return; }

    char name[MAX_FILE_NAME];
    strcpy(name, path);

    int found = -1;
    for (int i = 0; i < file_count; i++) {
        if (file_table[i].type == 0 && strcmp(file_table[i].name, name) == 0) {
            found = i;
            break;
        }
    }

    if (found < 0) {
        printf("  \033[1;31m[错误] 文件不存在: %s\033[0m\n", name);
        pause_screen();
        return;
    }

    // 释放磁盘块
    for (int i = 0; i < file_table[found].blocks_count; i++) {
        int block_id = file_table[found].start_block + i;
        if (block_id < MAX_DISK_BLOCKS) {
            bitmap_set(&sys->disk_bitmap, block_id, 0);
            virtual_disk[block_id].used = 0;
            virtual_disk[block_id].file_id = -1;
        }
    }

    // 从文件表中删除（简化：置空）
    memset(&file_table[found], 0, sizeof(FCB));

    printf("  \033[1;32m[成功] 文件已删除: %s\033[0m\n", name);
    pause_screen();
}

/*=============================================
 *  删除目录
 * ============================================*/

void delete_directory(SystemControl* sys, const char* path) {
    if (!initialized) { printf("  \033[1;31m请先初始化文件系统！\033[0m\n"); pause_screen(); return; }

    char name[MAX_FILE_NAME];
    strcpy(name, path);

    int found = -1;
    for (int i = 0; i < file_count; i++) {
        if (file_table[i].type == 1 && strcmp(file_table[i].name, name) == 0 && strcmp(file_table[i].path, "/") != 0) {
            found = i;
            break;
        }
    }

    if (found < 0) {
        printf("  \033[1;31m[错误] 目录不存在: /%s\033[0m\n", name);
        pause_screen();
        return;
    }

    // 检查是否为空目录
    for (int i = 0; i < file_count; i++) {
        if (file_table[i].parent_block == found) {
            printf("  \033[1;33m[警告] 目录非空，请先删除其中的文件！\033[0m\n");
            pause_screen();
            return;
        }
    }

    bitmap_set(&sys->disk_bitmap, file_table[found].start_block, 0);
    memset(&file_table[found], 0, sizeof(FCB));

    printf("  \033[1;32m[成功] 目录已删除: /%s\033[0m\n", name);
    pause_screen();
}

/*=============================================
 *  读取文件
 * ============================================*/

void read_file(SystemControl* sys, const char* path) {
    (void)sys; // 预留参数
    if (!initialized) { printf("  \033[1;31m请先初始化文件系统！\033[0m\n"); pause_screen(); return; }

    char name[MAX_FILE_NAME];
    strcpy(name, path);

    int found = -1;
    for (int i = 0; i < file_count; i++) {
        if (file_table[i].type == 0 && strcmp(file_table[i].name, name) == 0) {
            found = i;
            break;
        }
    }

    if (found < 0) {
        printf("  \033[1;31m[错误] 文件不存在: %s\033[0m\n", name);
        pause_screen();
        return;
    }

    FCB* f = &file_table[found];
    printf("\n  \033[1;33m--- 读取文件: %s ---\033[0m\n", f->name);
    printf("  大小: %d 字节  起始块: %d  占用块: %d\n\n",
           f->size, f->start_block, f->blocks_count);

    // 读取虚拟磁盘内容（模拟）
    printf("  \033[1;97m文件内容 (前 %d 字节):\033[0m\n  ", f->size > VIRTUAL_BLOCK_SIZE ? VIRTUAL_BLOCK_SIZE : f->size);
    for (int i = 0; i < VIRTUAL_BLOCK_SIZE && i < f->size; i++) {
        unsigned char c = virtual_disk[f->start_block].data[i];
        if (c >= 32 && c <= 126) printf("%c", c);
        else if (c == 0) printf("·");
        else printf("?");
    }
    printf("\n  \033[1;90m(首次写入后才会显示实际内容)\033[0m\n");
    pause_screen();
}

/*=============================================
 *  写入文件
 * ============================================*/

void write_file(SystemControl* sys, const char* path, const char* content) {
    if (!initialized) { printf("  \033[1;31m请先初始化文件系统！\033[0m\n"); pause_screen(); return; }

    char name[MAX_FILE_NAME];
    strcpy(name, path);

    int found = -1;
    for (int i = 0; i < file_count; i++) {
        if (file_table[i].type == 0 && strcmp(file_table[i].name, name) == 0) {
            found = i;
            break;
        }
    }

    if (found < 0) {
        printf("  \033[1;33m[提示] 文件不存在，先创建...\033[0m\n");
        create_file(sys, name, strlen(content));
        found = file_count - 1;
    }

    FCB* f = &file_table[found];
    int len = strlen(content);
    int bytes_to_write = len < VIRTUAL_BLOCK_SIZE ? len : VIRTUAL_BLOCK_SIZE;

    memcpy(virtual_disk[f->start_block].data, content, bytes_to_write);
    f->size = bytes_to_write;
    f->modify_time = time(NULL);

    printf("  \033[1;32m[成功] 写入 %d 字节到文件 %s\033[0m\n", bytes_to_write, f->name);
    pause_screen();
}

/*=============================================
 *  持久化保存
 * ============================================*/

void save_filesystem(SystemControl* sys, const char* filename) {
    FILE* fp = fopen(filename, "wb");
    if (!fp) {
        printf("  \033[1;31m[错误] 无法保存到文件: %s\033[0m\n", filename);
        pause_screen();
        return;
    }

    // 保存位示图
    fwrite(&sys->disk_bitmap, sizeof(BitMap), 1, fp);
    // 保存文件表
    fwrite(&file_count, sizeof(int), 1, fp);
    fwrite(file_table, sizeof(FCB), MAX_DISK_BLOCKS / 4, fp);
    // 保存虚拟磁盘数据
    fwrite(virtual_disk, sizeof(VirtualBlock), MAX_DISK_BLOCKS, fp);
    fclose(fp);

    printf("  \033[1;32m[成功] 文件系统已保存到: %s\033[0m\n", filename);
    pause_screen();
}

/*=============================================
 *  持久化加载
 * ============================================*/

void load_filesystem(SystemControl* sys, const char* filename) {
    FILE* fp = fopen(filename, "rb");
    if (!fp) {
        printf("  \033[1;31m[错误] 无法读取文件: %s\033[0m\n", filename);
        pause_screen();
        return;
    }

    fread(&sys->disk_bitmap, sizeof(BitMap), 1, fp);
    fread(&file_count, sizeof(int), 1, fp);
    fread(file_table, sizeof(FCB), MAX_DISK_BLOCKS / 4, fp);
    fread(virtual_disk, sizeof(VirtualBlock), MAX_DISK_BLOCKS, fp);
    fclose(fp);

    strcpy(sys->current_path, "/");
    printf("  \033[1;32m[成功] 文件系统已从 %s 恢复！\033[0m\n", filename);
    pause_screen();
}

/*=============================================
 *  文件系统统计
 * ============================================*/

void print_fs_stats(SystemControl* sys) {
    int files = 0, dirs = 0;
    for (int i = 0; i < file_count; i++) {
        if (file_table[i].type == 0) files++;
        else if (file_table[i].type == 1) dirs++;
    }

    printf("  总文件数: %d  总目录数: %d\n", files, dirs);
    printf("  已用块: %d / %d  使用率: %.1f%%\n",
           sys->disk_bitmap.used_blocks, sys->disk_bitmap.total_blocks,
           sys->disk_bitmap.used_blocks * 100.0 / sys->disk_bitmap.total_blocks);
}
