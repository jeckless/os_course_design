/**
 * module_memory.c - 内存管理模块
 * 实现：页式存储管理 + FIFO/LRU 页面置换 + 缺页处理 + 可视化
 *
 * 融合设计：内存页框分配与进程PCB的page_table联动，
 * 进程终止时自动释放其占用的所有内存页
 */

#include "os_simulator.h"

/*=============================================
 *  内存系统初始化
 * ============================================*/

void init_memory(SystemControl* sys) {
    sys->mem_pool.frame_count = MAX_FRAMES;
    sys->mem_pool.free_frame_count = MAX_FRAMES;

    for (int i = 0; i < MAX_FRAMES; i++) {
        sys->mem_pool.frames[i].frame_id = i;
        sys->mem_pool.frames[i].state = FRAME_FREE;
        sys->mem_pool.frames[i].pid = -1;
        sys->mem_pool.frames[i].page_id = -1;
        sys->mem_pool.frames[i].load_time = 0;
        sys->mem_pool.frames[i].last_access_time = 0;
    }

    // 初始化所有进程的页表
    for (int i = 0; i < MAX_PROCESSES; i++) {
        sys->page_tables[i].pid = -1;
        sys->page_tables[i].total_pages = 0;
        for (int j = 0; j < MAX_PAGES; j++) {
            sys->page_tables[i].entries[j].valid = 0;
            sys->page_tables[i].entries[j].frame_id = -1;
            sys->page_tables[i].entries[j].dirty = 0;
            sys->page_tables[i].entries[j].referenced = 0;
        }
    }

    printf("  \033[1;32m[内存管理] 系统初始化完成！\033[0m\n");
    printf("  物理内存: %d 个页框，每页 %d KB\n", MAX_FRAMES, PAGE_SIZE);
    printf("  虚拟内存: %d 个页面，每页 %d KB\n", MAX_PAGES, PAGE_SIZE);
}

/*=============================================
 *  物理内存状态可视化
 * ============================================*/

void print_frame_status(SystemControl* sys) {
    printf("\n");
    printf("  \033[1;36m═══════════════════════════════════════════\033[0m\n");
    printf("  \033[1;36m       物理内存页框状态 (共 %d 框)\033[0m\n",
           sys->mem_pool.frame_count);
    printf("  \033[1;36m═══════════════════════════════════════════\033[0m\n\n");

    printf("  \033[1;97m框号  PID   虚页号  状态    加载时间  最近访问\033[0m\n");
    printf("  \033[1;90m-------------------------------------------------------\033[0m\n");

    int occupied = 0;
    for (int i = 0; i < sys->mem_pool.frame_count; i++) {
        Frame* f = &sys->mem_pool.frames[i];
        if (f->state == FRAME_FREE) {
            printf("  \033[1;90m[%3d]  ---   ---    空闲      ---       ---\033[0m\n", i);
        } else {
            occupied++;
            printf("  \033[1;97m[%3d]\033[0m \033[1;33mP%-4d\033[0m \033[1;36m%3d\033[0m    \033[1;32m占用\033[0m     %3d       %3d\n",
                   f->frame_id, f->pid, f->page_id, f->load_time, f->last_access_time);
        }
    }

    printf("  \033[1;90m-------------------------------------------------------\033[0m\n");
    printf("  \033[1;32m空闲页框: %d / %d   已占用: %d   占用率: %.1f%%\033[0m\n",
           sys->mem_pool.free_frame_count, sys->mem_pool.frame_count,
           occupied, occupied * 100.0 / sys->mem_pool.frame_count);
    pause_screen();
}

/*=============================================
 *  页表查看
 * ============================================*/

void print_page_table(PCB* p) {
    if (!p) return;

    PageTable* pt = NULL;
    for (int i = 0; i < MAX_PROCESSES; i++) {
        if (pt && pt->pid == p->pid) { pt = &pt[i]; break; }
    }

    printf("  进程 %s (PID=%d) 页表:\n", p->name, p->pid);
    printf("  \033[1;97m  虚页号  有效位  页框号  脏位  访问位\033[0m\n");
    printf("  \033[1;90m  ----------------------------------------\033[0m\n");

    for (int i = 0; i < p->page_table_size; i++) {
        int valid = p->page_table[i] >= 0 ? 1 : 0;
        int frame = p->page_table[i];
        printf("  \033[1;97m  %4d\033[0m    \033[1;%cm%d\033[0m    %4d   %4s   %4s\n",
               i, valid ? '3' : '1', valid, frame,
               valid ? "\033[1;33m是\033[0m" : "否",
               valid ? "\033[1;32m1\033[0m" : "0");
    }
}

/*=============================================
 *  分配内存页给进程
 * ============================================*/

int allocate_pages_for_process(SystemControl* sys, PCB* p, int num_pages) {
    if (num_pages <= 0) num_pages = 1;
    if (sys->mem_pool.free_frame_count < num_pages) {
        printf("  \033[1;31m[警告] 内存不足！需要 %d 页，但只有 %d 页空闲\033[0m\n",
               num_pages, sys->mem_pool.free_frame_count);
        return 0;
    }

    int allocated = 0;
    for (int i = 0; i < sys->mem_pool.frame_count && allocated < num_pages; i++) {
        if (sys->mem_pool.frames[i].state == FRAME_FREE) {
            sys->mem_pool.frames[i].state = FRAME_USED;
            sys->mem_pool.frames[i].pid = p->pid;
            sys->mem_pool.frames[i].page_id = allocated;
            sys->mem_pool.frames[i].load_time = 0;
            sys->mem_pool.frames[i].last_access_time = 0;
            sys->mem_pool.free_frame_count--;
            allocated++;
        }
    }

    p->num_pages = allocated;
    p->page_table_size = allocated;
    for (int i = 0; i < allocated; i++) {
        p->page_table[i] = i; // 简化：顺序分配
    }

    return allocated;
}

/*=============================================
 *  FIFO 置换算法
 * ============================================*/

int fifo_replace(SystemControl* sys, int new_pid, int new_page_id) {
    int oldest_frame = 0;
    int oldest_time = sys->mem_pool.frames[0].load_time;

    for (int i = 1; i < sys->mem_pool.frame_count; i++) {
        if (sys->mem_pool.frames[i].load_time < oldest_time) {
            oldest_time = sys->mem_pool.frames[i].load_time;
            oldest_frame = i;
        }
    }

    Frame* f = &sys->mem_pool.frames[oldest_frame];
    printf("  \033[1;33m  [FIFO置换] 页框 %d (原 P%d-页%d)\033[0m → \033[1;32m新 P%d-页%d\033[0m\n",
           oldest_frame, f->pid, f->page_id, new_pid, new_page_id);
    return oldest_frame;
}

/*=============================================
 *  LRU 置换算法
 * ============================================*/

int lru_replace(SystemControl* sys, int new_pid, int new_page_id) {
    int lru_frame = 0;
    int oldest_time = sys->mem_pool.frames[0].last_access_time;

    for (int i = 1; i < sys->mem_pool.frame_count; i++) {
        if (sys->mem_pool.frames[i].last_access_time < oldest_time) {
            oldest_time = sys->mem_pool.frames[i].last_access_time;
            lru_frame = i;
        }
    }

    Frame* f = &sys->mem_pool.frames[lru_frame];
    printf("  \033[1;33m  [LRU置换] 页框 %d (原 P%d-页%d, 最近访问t=%d)\033[0m → \033[1;32m新 P%d-页%d\033[0m\n",
           lru_frame, f->pid, f->page_id, f->last_access_time, new_pid, new_page_id);
    return lru_frame;
}

/*=============================================
 *  缺页中断处理
 * ============================================*/

void page_fault_handler(SystemControl* sys, int pid, int page_id, ReplacementAlgo algo) {
    // 查找是否有空闲页框
    int free_frame = -1;
    for (int i = 0; i < sys->mem_pool.frame_count; i++) {
        if (sys->mem_pool.frames[i].state == FRAME_FREE) {
            free_frame = i;
            break;
        }
    }

    int replaced_frame;

    if (free_frame >= 0) {
        replaced_frame = free_frame;
        printf("  \033[1;32m  [调入] 进程 P%d 虚页 %d → 空闲页框 %d\033[0m\n",
               pid, page_id, free_frame);
    } else {
        // 需要置换
        if (algo == REPL_FIFO) {
            replaced_frame = fifo_replace(sys, pid, page_id);
        } else {
            replaced_frame = lru_replace(sys, pid, page_id);
        }
    }

    // 执行置换/调入
    Frame* f = &sys->mem_pool.frames[replaced_frame];
    f->pid = pid;
    f->page_id = page_id;
    f->load_time = clock();
    f->last_access_time = clock();
    f->state = FRAME_USED;
    sys->mem_pool.free_frame_count--;
}

/*=============================================
 *  模拟页面访问
 * ============================================*/

void simulate_page_access(SystemControl* sys) {
    printf("\n  \033[1;33m--- 模拟页面访问序列 ---\033[0m\n\n");
    printf("  选择置换算法: \033[1;97m[1] FIFO   [2] LRU\033[0m\n");
    printf("  请选择: ");
    int algo_choice = 1;
    scanf("%d", &algo_choice);
    clear_input_buffer();
    ReplacementAlgo algo = (algo_choice == 2) ? REPL_LRU : REPL_FIFO;
    const char* algo_name = (algo == REPL_FIFO) ? "FIFO" : "LRU";

    // 生成测试页面访问序列
    int sequence[] = {1, 2, 3, 4, 1, 2, 5, 1, 2, 3, 4, 5, 7, 8, 1, 2};
    int seq_len = sizeof(sequence) / sizeof(sequence[0]);

    printf("\n  访问序列: ");
    for (int i = 0; i < seq_len; i++) printf("%d ", sequence[i]);
    printf("\n  算法: %s   物理页框数: %d\n", algo_name, sys->mem_pool.frame_count);

    printf("\n  \033[1;97m时间  访问页  结果       缺页  置换\033[0m\n");
    printf("  \033[1;90m----------------------------------------\033[0m\n");

    MemStats stats;
    memset(&stats, 0, sizeof(stats));

    // 初始化内存（占用部分页框，模拟已有进程）
    int init_pages = 3;
    for (int i = 0; i < init_pages && i < sys->mem_pool.frame_count; i++) {
        sys->mem_pool.frames[i].state = FRAME_USED;
        sys->mem_pool.frames[i].pid = 0;
        sys->mem_pool.frames[i].page_id = 0;
        sys->mem_pool.frames[i].load_time = 0;
        sys->mem_pool.frames[i].last_access_time = 0;
        sys->mem_pool.free_frame_count--;
    }

    int page_hits = 0;
    int page_faults = 0;
    int visit_time = 0;
    (void)visit_time;

    for (int t = 0; t < seq_len; t++) {
        int page_id = sequence[t];
        int hit = 0;

        // 检查页是否已在内存
        for (int i = 0; i < sys->mem_pool.frame_count; i++) {
            if (sys->mem_pool.frames[i].state == FRAME_USED &&
                sys->mem_pool.frames[i].page_id == page_id &&
                sys->mem_pool.frames[i].pid == 1) {
                hit = 1;
                sys->mem_pool.frames[i].last_access_time = t;
                break;
            }
        }

        if (hit) {
            page_hits++;
            printf("  \033[1;97m  %2d\033[0m    \033[1;36m%2d\033[0m    \033[1;32m命中(Hit)\033[0m        -       -\n", t, page_id);
        } else {
            page_faults++;
            printf("  \033[1;97m  %2d\033[0m    \033[1;36m%2d\033[0m    \033[1;31m缺页(Fault)\033[0m   \033[1;33m+1\033[0m     ", t, page_id);

            // 查找是否在已有进程页表中（简化：直接分配新页框或置换）
            int free_frame = -1;
            for (int i = 0; i < sys->mem_pool.frame_count; i++) {
                if (sys->mem_pool.frames[i].state == FRAME_FREE) {
                    free_frame = i;
                    break;
                }
            }

            if (free_frame >= 0) {
                sys->mem_pool.frames[free_frame].state = FRAME_USED;
                sys->mem_pool.frames[free_frame].pid = 1;
                sys->mem_pool.frames[free_frame].page_id = page_id;
                sys->mem_pool.frames[free_frame].load_time = t;
                sys->mem_pool.frames[free_frame].last_access_time = t;
                sys->mem_pool.free_frame_count--;
                printf("\033[1;32m调入页框%d\033[0m\n", free_frame);
            } else {
                // 置换
                if (algo == REPL_FIFO) {
                    int oldest = 0;
                    int oldest_time = sys->mem_pool.frames[0].load_time;
                    for (int i = 1; i < sys->mem_pool.frame_count; i++) {
                        if (sys->mem_pool.frames[i].load_time < oldest_time) {
                            oldest_time = sys->mem_pool.frames[i].load_time;
                            oldest = i;
                        }
                    }
                    printf("\033[1;31m置换页框%d\033[0m\n", oldest);
                    sys->mem_pool.frames[oldest].pid = 1;
                    sys->mem_pool.frames[oldest].page_id = page_id;
                    sys->mem_pool.frames[oldest].load_time = t;
                    sys->mem_pool.frames[oldest].last_access_time = t;
                } else {
                    int lru = 0;
                    int oldest = sys->mem_pool.frames[0].last_access_time;
                    for (int i = 1; i < sys->mem_pool.frame_count; i++) {
                        if (sys->mem_pool.frames[i].last_access_time < oldest) {
                            oldest = sys->mem_pool.frames[i].last_access_time;
                            lru = i;
                        }
                    }
                    printf("\033[1;31m置换页框%d(LRU)\033[0m\n", lru);
                    sys->mem_pool.frames[lru].pid = 1;
                    sys->mem_pool.frames[lru].page_id = page_id;
                    sys->mem_pool.frames[lru].load_time = t;
                    sys->mem_pool.frames[lru].last_access_time = t;
                }
            }
        }
        visit_time++;
    }

    printf("\n  \033[1;90m----------------------------------------\033[0m\n");
    printf("  \033[1;33m缺页次数: %d / %d\033[0m\n", page_faults, seq_len);
    printf("  \033[1;32m命中次数: %d / %d\033[0m\n", page_hits, seq_len);
    printf("  \033[1;36m缺页率: %.2f%%\033[0m    \033[1;36m命中率: %.2f%%\033[0m\n",
           page_faults * 100.0 / seq_len, page_hits * 100.0 / seq_len);

    pause_screen();
}

/*=============================================
 *  两种置换算法对比
 * ============================================*/

void compare_replacement_algorithms(SystemControl* sys) {
    printf("\n  \033[1;36m═══════════════════════════════════════════\033[0m\n");
    printf("  \033[1;36m     FIFO vs LRU 页面置换算法对比\033[0m\n");
    printf("  \033[1;36m═══════════════════════════════════════════\033[0m\n\n");

    int sequence[] = {7, 0, 1, 2, 0, 3, 0, 4, 2, 3, 0, 3, 2, 1, 2, 0, 1, 7, 0, 1};
    int seq_len = sizeof(sequence) / sizeof(sequence[0]);

    printf("  访问序列长度: %d\n", seq_len);
    printf("  物理页框数: %d\n\n", sys->mem_pool.frame_count);

    // FIFO 统计
    int fifo_faults = 0;

    // 简化FIFO模拟（假设3个页框）
    int fifo_frames[3] = {-1, -1, -1};
    int fifo_time[3] = {0, 0, 0};

    for (int t = 0; t < seq_len; t++) {
        int page = sequence[t];
        int hit = 0;
        for (int i = 0; i < 3; i++) {
            if (fifo_frames[i] == page) { hit = 1; break; }
        }
        if (!hit) {
            fifo_faults++;
            // 找最旧的
            int oldest = 0;
            for (int i = 1; i < 3; i++) {
                if (fifo_time[i] < fifo_time[oldest]) oldest = i;
            }
            fifo_frames[oldest] = page;
            fifo_time[oldest] = t + 1;
        }
    }

            // LRU 统计（使用单独变量避免与lru_replace函数冲突）
            int lru_faults = 0;
            int lru_sim_frames[3] = {-1, -1, -1};
            int lru_sim_access[3] = {0, 0, 0};

            for (int t = 0; t < seq_len; t++) {
                int page = sequence[t];
                int hit = 0;
                for (int i = 0; i < 3; i++) {
                    if (lru_sim_frames[i] == page) { hit = 1; lru_sim_access[i] = t; break; }
                }
                if (!hit) {
                    lru_faults++;
                    // 找最久未访问的
                    int lru_i = 0;
                    for (int i = 1; i < 3; i++) {
                        if (lru_sim_access[i] < lru_sim_access[lru_i]) lru_i = i;
                    }
                    lru_sim_frames[lru_i] = page;
                    lru_sim_access[lru_i] = t;
                }
            }

    printf("  \033[1;97m%-10s %-15s %-15s %-12s\033[0m\n", "算法", "缺页次数", "缺页率", "命中率");
    printf("  \033[1;90m----------------------------------------------\033[0m\n");
    printf("  \033[1;97m%-10s\033[0m \033[1;33m%-15d\033[0m \033[1;36m%-15.2f%%\033[0m \033[1;32m%-12.2f%%\033[0m\n",
           "FIFO", fifo_faults, fifo_faults * 100.0 / seq_len, (seq_len - fifo_faults) * 100.0 / seq_len);
    printf("  \033[1;97m%-10s\033[0m \033[1;33m%-15d\033[0m \033[1;36m%-15.2f%%\033[0m \033[1;32m%-12.2f%%\033[0m\n",
           "LRU", lru_faults, lru_faults * 100.0 / seq_len, (seq_len - lru_faults) * 100.0 / seq_len);

    printf("\n  \033[1;90m----------------------------------------------\033[0m\n");
    printf("  \033[1;32m分析: \033[0m");
    if (lru_faults < fifo_faults) {
        printf("LRU 缺页率更低，因为访问序列具有局部性特征，LRU能更好利用这一特性。\n");
    } else if (fifo_faults < lru_faults) {
        printf("FIFO 在该访问序列下缺页率更低。\n");
    } else {
        printf("两种算法在该访问序列下缺页率相同。\n");
    }
    printf("  \033[1;35mFIFO实现简单但可能产生Belady异常；LRU性能好但实现开销较大。\033[0m\n");

    pause_screen();
}

void print_mem_stats(MemStats* stats) {
    printf("  总访问次数: %d  缺页次数: %d  缺页率: %.2f%%\n",
           stats->total_accesses, stats->total_faults, stats->fault_rate * 100);
}
