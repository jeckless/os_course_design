/**
 * main.c - 操作系统模拟器综合系统主入口
 *
 * 模块一：进程调度（FCFS / SJF / 优先级 / 时间片轮转）
 * 模块二：内存管理（页式存储 + FIFO / LRU 置换）
 * 模块三：文件系统（虚拟磁盘 + 树形目录 + CRUD）
 *
 * 三个模块有机融合：一个进程从创建→调度→分配内存页→操作文件→结束释放资源
 */

#include "os_simulator.h"

/* 打印彩色标题横幅 */
void banner(const char* title) {
    printf("\n");
    printf("\033[1;36m╔═══════════════════════════════════════════════════════════╗\033[0m\n");
    printf("\033[1;36m║\033[0m");
    int title_len = strlen(title);
    int pad = (58 - title_len) / 2;
    printf("%*s%s%*s", pad, "", title, pad + (title_len % 2 == 0 ? 0 : 1), "");
    printf("\033[1;36m║\033[0m\n");
    printf("\033[1;36m╚═══════════════════════════════════════════════════════════╝\033[0m\n");
}

/* 打印分隔线 */
void print_separator(void) {
    printf("\033[1;90m━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━\033[0m\n");
}

/* 暂停等待 */
void pause_screen(void) {
    printf("\n\033[1;90m按 Enter 键继续...\033[0m");
    getchar();
}

/* 清空输入缓冲 */
void clear_input_buffer(void) {
    int c;
    while ((c = getchar()) != '\n' && c != EOF);
}

/* 进程状态转字符串 */
char* state_to_string(ProcessState s) {
    switch (s) {
        case PROC_NEW:        return "\033[1;33m新建\033[0m";
        case PROC_READY:      return "\033[1;36m就绪\033[0m";
        case PROC_RUNNING:    return "\033[1;32m运行\033[0m";
        case PROC_WAITING:    return "\033[1;35m阻塞\033[0m";
        case PROC_TERMINATED: return "\033[1;31m终止\033[0m";
        default:              return "\033[1;90m未知\033[0m";
    }
}

/* 当前时间字符串（调试用）*/
char* time_str(void) {
    static char buf[32];
    time_t now = time(NULL);
    struct tm* t = localtime(&now);
    strftime(buf, sizeof(buf), "%H:%M:%S", t);
    return buf;
}

/*=============================================
 *  主菜单 — 系统入口
 * ============================================*/
void menu_main(SystemControl* sys) {
    int choice;

    do {
        banner("操作系统模拟器综合系统 v1.0");
        printf("\033[1;37m  模块一\033[0m  \033[1;33m进程调度\033[0m    | PCB + 4种调度算法 + 甘特图\n");
        printf("\033[1;37m  模块二\033[0m  \033[1;32m内存管理\033[0m    | 页式存储 + FIFO/LRU置换 + 缺页分析\n");
        printf("\033[1;37m  模块三\033[0m  \033[1;35m文件系统\033[0m    | 虚拟磁盘 + 树形目录 + 文件CRUD\n");
        print_separator();
        printf("\n");
        printf("  \033[1;97m[1]\033[0m  \033[1;33m模块一：进程调度\033[0m\n");
        printf("  \033[1;97m[2]\033[0m  \033[1;32m模块二：内存管理\033[0m\n");
        printf("  \033[1;97m[3]\033[0m  \033[1;35m模块三：文件系统\033[0m\n");
        print_separator();
        printf("  \033[1;97m[4]\033[0m  \033[1;36m综合演示\033[0m    — 从创建进程到资源释放的完整生命周期\n");
        printf("  \033[1;97m[5]\033[0m  \033[1;34m性能对比分析\033[0m  — 调度算法 vs 置换算法对比\n");
        print_separator();
        printf("  \033[1;97m[0]\033[0m  \033[1;90m退出系统\033[0m\n");
        print_separator();
        printf("\n  请选择 [0-5]: ");

        if (scanf("%d", &choice) != 1) {
            clear_input_buffer();
            choice = -1;
        }
        clear_input_buffer();

        switch (choice) {
            case 1:
                menu_scheduler(sys);
                break;
            case 2:
                menu_memory(sys);
                break;
            case 3:
                menu_filesystem(sys);
                break;
            case 4:
                printf("\n  \033[1;36m>> 综合演示模式（建设中...）\033[0m\n");
                printf("  将在完整框架搭建后实现：\n");
                printf("  创建进程 → PCB分配 → 页表构建 → 调度执行 → 内存置换 → 文件操作 → 资源释放\n");
                pause_screen();
                break;
            case 5:
                compare_all_algorithms(sys);
                break;
            case 0:
                banner("感谢使用！再见~");
                exit(0);
            default:
                printf("\n  \033[1;31m无效选择，请输入 0-5\033[0m\n");
                pause_screen();
        }
    } while (choice != 0);
}

/*=============================================
 *  模块一：进程调度菜单（骨架）
 * ============================================*/
void menu_scheduler(SystemControl* sys) {
    int choice;
    do {
        banner("模块一：进程调度");
        printf("  当前进程数: \033[1;33m%d\033[0m / %d\n\n", sys->process_count, MAX_PROCESSES);
        printf("  \033[1;97m[1]\033[0m  添加进程（交互式输入）\n");
        printf("  \033[1;97m[2]\033[0m  查看所有进程\n");
        printf("  \033[1;97m[3]\033[0m  清空所有进程\n");
        print_separator();
        printf("  \033[1;97m[4]\033[0m  FCFS 先来先服务\n");
        printf("  \033[1;97m[5]\033[0m  SJF  短作业优先\n");
        printf("  \033[1;97m[6]\033[0m  优先级调度\n");
        printf("  \033[1;97m[7]\033[0m  RR   时间片轮转\n");
        print_separator();
        printf("  \033[1;97m[0]\033[0m  返回主菜单\n");
        printf("\n  请选择 [0-7]: ");

        if (scanf("%d", &choice) != 1) { clear_input_buffer(); choice = -1; }
        clear_input_buffer();

        switch (choice) {
            case 1: add_process_interactive(sys); break;
            case 2: view_all_processes(sys);     break;
            case 3: clear_all_processes(sys);     break;
            case 4: run_scheduler(sys, ALGO_FCFS);     break;
            case 5: run_scheduler(sys, ALGO_SJF);        break;
            case 6: run_scheduler(sys, ALGO_PRIORITY);   break;
            case 7: run_scheduler(sys, ALGO_RR);        break;
            case 0: break;
            default: printf("\n  \033[1;31m无效选择\033[0m\n"); pause_screen();
        }
    } while (choice != 0);
}

/*=============================================
 *  模块二：内存管理菜单（骨架）
 * ============================================*/
void menu_memory(SystemControl* sys) {
    int choice;
    do {
        banner("模块二：内存管理");
        printf("  物理页框: \033[1;32m%d\033[0m 个空闲 / 共 \033[1;33m%d\033[0m 个\n\n",
               sys->mem_pool.free_frame_count, sys->mem_pool.frame_count);
        printf("  \033[1;97m[1]\033[0m  初始化内存系统\n");
        printf("  \033[1;97m[2]\033[0m  查看物理内存状态\n");
        printf("  \033[1;97m[3]\033[0m  模拟页面访问\n");
        printf("  \033[1;97m[4]\033[0m  FIFO 页面置换\n");
        printf("  \033[1;97m[5]\033[0m  LRU  页面置换\n");
        print_separator();
        printf("  \033[1;97m[6]\033[0m  对比两种置换算法\n");
        print_separator();
        printf("  \033[1;97m[0]\033[0m  返回主菜单\n");
        printf("\n  请选择 [0-6]: ");

        if (scanf("%d", &choice) != 1) { clear_input_buffer(); choice = -1; }
        clear_input_buffer();

        switch (choice) {
            case 1: init_memory(sys); break;
            case 2: print_frame_status(sys); break;
            case 3: simulate_page_access(sys); break;
            case 4: sys->current_repl = REPL_FIFO; printf("  已切换为 FIFO 算法\n"); pause_screen(); break;
            case 5: sys->current_repl = REPL_LRU;  printf("  已切换为 LRU 算法\n"); pause_screen(); break;
            case 6: compare_replacement_algorithms(sys); break;
            case 0: break;
            default: printf("\n  \033[1;31m无效选择\033[0m\n"); pause_screen();
        }
    } while (choice != 0);
}

/*=============================================
 *  模块三：文件系统菜单（骨架）
 * ============================================*/
void menu_filesystem(SystemControl* sys) {
    int choice;
    do {
        banner("模块三：文件系统");
        printf("  当前路径: \033[1;36m%s\033[0m\n", sys->current_path);
        printf("  磁盘: \033[1;32m%d\033[0m 空闲块 / 共 \033[1;33m%d\033[0m 块  使用率 %.1f%%\n\n",
               sys->disk_bitmap.free_blocks, sys->disk_bitmap.total_blocks,
               sys->disk_bitmap.total_blocks > 0
               ? (sys->disk_bitmap.used_blocks * 100.0 / sys->disk_bitmap.total_blocks) : 0);
        printf("  \033[1;97m[1]\033[0m  初始化虚拟磁盘\n");
        printf("  \033[1;97m[2]\033[0m  查看磁盘使用情况（位示图）\n");
        printf("  \033[1;97m[3]\033[0m  列出当前目录\n");
        printf("  \033[1;97m[4]\033[0m  创建文件\n");
        printf("  \033[1;97m[5]\033[0m  读取文件\n");
        printf("  \033[1;97m[6]\033[0m  写入文件\n");
        printf("  \033[1;97m[7]\033[0m  删除文件\n");
        printf("  \033[1;97m[8]\033[0m  创建目录\n");
        printf("  \033[1;97m[9]\033[0m  删除目录\n");
        print_separator();
        printf("  \033[1;97m[0]\033[0m  返回主菜单\n");
        printf("\n  请选择 [0-9]: ");

        if (scanf("%d", &choice) != 1) { clear_input_buffer(); choice = -1; }
        clear_input_buffer();

        switch (choice) {
            case 1: init_filesystem(sys); break;
            case 2: print_bitmap_status(sys); break;
            case 3: list_directory(sys, sys->current_path); break;
            case 4: { char path[128]; printf("  输入文件路径: "); scanf("%s", path); clear_input_buffer(); create_file(sys, path, 1024); } break;
            case 5: { char path[128]; printf("  输入文件路径: "); scanf("%s", path); clear_input_buffer(); read_file(sys, path); } break;
            case 6: { char path[128], content[512]; printf("  输入文件路径: "); scanf("%s", path); clear_input_buffer(); printf("  输入内容: "); fgets(content, sizeof(content), stdin); content[strlen(content)-1]=0; write_file(sys, path, content); } break;
            case 7: { char path[128]; printf("  输入文件路径: "); scanf("%s", path); clear_input_buffer(); delete_file(sys, path); } break;
            case 8: { char path[128]; printf("  输入目录路径: "); scanf("%s", path); clear_input_buffer(); create_directory(sys, path); } break;
            case 9: { char path[128]; printf("  输入目录路径: "); scanf("%s", path); clear_input_buffer(); delete_directory(sys, path); } break;
            case 0: break;
            default: printf("\n  \033[1;31m无效选择\033[0m\n"); pause_screen();
        }
    } while (choice != 0);
}

/*=============================================
 *  主函数
 * ============================================*/
int main(void) {
    // 初始化全局控制系统
    SystemControl sys;
    memset(&sys, 0, sizeof(sys));

    sys.next_pid = 1;
    sys.process_count = 0;
    sys.time_slice = 4;          // 默认时间片4
    sys.current_algo = ALGO_FCFS;
    sys.current_repl = REPL_FIFO;

    // 初始化三个子系统
    init_memory(&sys);
    init_filesystem(&sys);

    printf("\033[1;32m[系统] 初始化完成！时间片=%d，置换算法=FIFO\033[0m\n",
           sys.time_slice);

    // 启动主菜单
    menu_main(&sys);

    return 0;
}
