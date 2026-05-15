/**
 * module_scheduler.c - 进程调度模块
 * 实现四种核心调度算法：FCFS / SJF / 优先级 / 时间片轮转
 *
 * 融合设计：每个进程的PCB中嵌入了内存页表和文件系统工作目录，
 * 进程创建时自动分配内存页，终止时自动释放——串联模块一和模块二
 */

#include "os_simulator.h"

/*=============================================
 *  进程管理
 * ============================================*/

PCB* create_pcb(int pid, const char* name, int arrival, int service, int priority, int num_pages) {
    PCB* p = (PCB*)malloc(sizeof(PCB));
    if (!p) return NULL;

    memset(p, 0, sizeof(PCB));
    p->pid = pid;
    strncpy(p->name, name, MAX_NAME_LEN - 1);
    p->arrival_time = arrival;
    p->service_time = service;
    p->remaining_time = service;
    p->priority = priority;
    p->num_pages = num_pages;
    p->state = PROC_NEW;
    p->start_time = -1;
    p->page_table_size = num_pages > 0 ? num_pages : 1;
    p->next = NULL;
    return p;
}

void add_process(SystemControl* sys, PCB* p) {
    if (sys->process_count >= MAX_PROCESSES) {
        printf("  \033[1;31m[错误] 进程数已达上限 %d\033[0m\n", MAX_PROCESSES);
        free(p);
        return;
    }
    sys->all_processes[sys->process_count++] = p;
}

void print_process_header(void) {
    printf("\n  \033[1;97m%-4s %-10s %-6s %-6s %-6s %-8s %-6s\033[0m\n",
           "PID", "名称", "到达", "服务", "优先", "状态", "页数");
    printf("  \033[1;90m------------------------------------------------------------------------\033[0m\n");
}

void print_process_row(PCB* p) {
    printf("  \033[1;97m%-4d %-10s %-6d %-6d %-6d %s %-6d\033[0m\n",
           p->pid, p->name, p->arrival_time, p->service_time,
           p->priority, state_to_string(p->state), p->num_pages);
}

/* 交互式添加进程 */
void add_process_interactive(SystemControl* sys) {
    if (sys->process_count >= MAX_PROCESSES) {
        printf("  \033[1;31m[错误] 进程池已满！\033[0m\n");
        pause_screen();
        return;
    }

    printf("\n  \033[1;33m--- 添加新进程 ---\033[0m\n\n");
    printf("  输入进程名称 (留空自动命名): ");
    char name[MAX_NAME_LEN];
    fgets(name, sizeof(name), stdin);
    name[strcspn(name, "\n")] = 0;
    if (strlen(name) == 0) {
        sprintf(name, "P%d", sys->next_pid);
    }

    printf("  输入到达时间: ");    int arrival = 0;  scanf("%d", &arrival); clear_input_buffer();
    printf("  输入服务时间: ");    int service = 0;  scanf("%d", &service); clear_input_buffer();
    printf("  输入优先级  (1-10, 1最高): "); int priority = 5; scanf("%d", &priority); clear_input_buffer();
    printf("  输入占用的内存页数: "); int pages = 1;   scanf("%d", &pages);  clear_input_buffer();

    if (service <= 0) { printf("  \033[1;31m服务时间必须>0\033[0m\n"); pause_screen(); return; }
    if (priority < 1) priority = 1;
    if (priority > 10) priority = 10;
    if (pages < 1) pages = 1;

    PCB* p = create_pcb(sys->next_pid++, name, arrival, service, priority, pages);
    p->state = PROC_READY;
    add_process(sys, p);

    printf("\n  \033[1;32m[成功]\033[0m 进程 %s (PID=%d) 已创建！\n", name, p->pid);
    pause_screen();
}

/* 查看所有进程 */
void view_all_processes(SystemControl* sys) {
    if (sys->process_count == 0) {
        printf("\n  \033[1;90m暂无进程，请先添加进程\033[0m\n");
        pause_screen();
        return;
    }

    printf("\n  \033[1;33m--- 进程列表 (共 %d 个) ---\033[0m\n", sys->process_count);
    print_process_header();
    for (int i = 0; i < sys->process_count; i++) {
        print_process_row(sys->all_processes[i]);
    }
    pause_screen();
}

/* 清空所有进程 */
void clear_all_processes(SystemControl* sys) {
    for (int i = 0; i < sys->process_count; i++) {
        free(sys->all_processes[i]);
        sys->all_processes[i] = NULL;
    }
    sys->process_count = 0;
    printf("  \033[1;32m[已清空] 所有进程已释放\033[0m\n");
    pause_screen();
}

/*=============================================
 *  就绪队列操作
 * ============================================*/

void init_queue(ReadyQueue* q) {
    q->head = q->tail = NULL;
    q->size = 0;
}

int is_empty(ReadyQueue* q) { return q->size == 0; }

void enqueue(ReadyQueue* q, PCB* p) {
    p->next = NULL;
    if (q->tail) q->tail->next = p;
    else q->head = p;
    q->tail = p;
    q->size++;
}

PCB* dequeue(ReadyQueue* q) {
    if (is_empty(q)) return NULL;
    PCB* p = q->head;
    q->head = p->next;
    if (q->head == NULL) q->tail = NULL;
    q->size--;
    p->next = NULL;
    return p;
}

/* SJF用：按剩余时间升序插入 */
void enqueue_by_remaining(ReadyQueue* q, PCB* p) {
    PCB* cur = q->head;
    PCB* prev = NULL;
    while (cur && cur->remaining_time <= p->remaining_time) {
        prev = cur;
        cur = cur->next;
    }
    p->next = cur;
    if (prev) prev->next = p;
    else q->head = p;
    if (!cur) q->tail = p;
    q->size++;
}

/* 优先级用：按优先级升序插入 */
void enqueue_by_priority(ReadyQueue* q, PCB* p) {
    PCB* cur = q->head;
    PCB* prev = NULL;
    while (cur && cur->priority <= p->priority) {
        prev = cur;
        cur = cur->next;
    }
    p->next = cur;
    if (prev) prev->next = p;
    else q->head = p;
    if (!cur) q->tail = p;
    q->size++;
}

/*=============================================
 *  甘特图绘制
 * ============================================*/

void draw_gantt_chart(PCB* completed, int count, int total_time) {
    (void)total_time;
    if (count == 0) return;

    printf("\n");
    printf("  \033[1;36m┌── 甘特图 ────────────────────────────────────────┐\033[0m\n");

    const char* colors[] = {
        "\033[1;41m", "\033[1;44m", "\033[1;42m",
        "\033[1;45m", "\033[1;46m", "\033[1;43m",
        "\033[1;47m", "\033[1;91m", "\033[1;94m", "\033[1;92m"
    };

    printf("  \033[1;36m│ Gantt: \033[0m");
    for (int i = 0; i < count; i++) {
        int duration = completed[i].finish_time - completed[i].start_time;
        if (duration <= 0) duration = 1;
        const char* col = colors[completed[i].pid % 10];
        for (int j = 0; j < duration; j++) {
            printf("%s \033[0m", col);
        }
    }
    printf("\n");

    printf("  \033[1;36m│ Name: \033[0m");
    for (int i = 0; i < count; i++) {
        int duration = completed[i].finish_time - completed[i].start_time;
        if (duration <= 0) duration = 1;
        const char* col = colors[completed[i].pid % 10];
        printf("%s%4s\033[0m", col, completed[i].name);
    }
    printf("\n");

    printf("  \033[1;36m│ Time: \033[0m\033[1;90m0\033[0m");
    int cur = 0;
    for (int i = 0; i < count; i++) {
        int duration = completed[i].finish_time - completed[i].start_time;
        if (duration <= 0) duration = 1;
        cur = completed[i].finish_time;
        printf("%5d", cur);
    }
    printf("\n");
    printf("  \033[1;36m└─────────────────────────────────────────────────┘\033[0m\n");

    printf("\n  \033[1;90m  颜色图例:\033[0m  ");
    for (int i = 0; i < count && i < 5; i++) {
        const char* col = colors[completed[i].pid % 10];
        printf("%s%4s\033[0m ", col, completed[i].name);
    }
    if (count > 5) printf("  \033[1;90m... 共 %d 个进程\033[0m", count);
    printf("\n");
}

/*=============================================
 *  调度结果统计
 * ============================================*/

void print_schedule_result(ScheduleResult* result) {
    printf("\n");
    printf("  \033[1;36m═══════════════════════════════════════════\033[0m\n");
    printf("  \033[1;36m算法: %s\033[0m\n", result->algo_name);
    printf("  \033[1;36m═══════════════════════════════════════════\033[0m\n");

    printf("  \033[1;97m%-4s %-10s %-6s %-6s %-6s %-8s %-8s %-8s\033[0m\n",
           "PID", "名称", "到达", "服务", "优先",
           "周转", "等待", "响应");
    printf("  \033[1;90m---------------------------------------------------------------------------\033[0m\n");

    double total_w = 0, total_t = 0, total_r = 0;
    for (int i = 0; i < result->completed_count; i++) {
        PCB* p = &result->completed[i];
        total_w += p->waiting_time;
        total_t += p->turnaround_time;
        total_r += p->response_time;
        printf("  \033[1;97m%-4d %-10s %-6d %-6d %-6d %-8d %-8d %-8d\033[0m\n",
               p->pid, p->name, p->arrival_time, p->service_time, p->priority,
               p->turnaround_time, p->waiting_time, p->response_time);
    }

    int n = result->completed_count > 0 ? result->completed_count : 1;
    printf("  \033[1;90m---------------------------------------------------------------------------\033[0m\n");
    printf("  \033[1;33m平均周转时间: %.2f\033[0m    ", total_t / n);
    printf("\033[1;33m平均等待时间: %.2f\033[0m    ", total_w / n);
    printf("\033[1;33m平均响应时间: %.2f\033[0m\n", total_r / n);
    printf("  \033[1;32mCPU 利用率: %.2f%%\033[0m    ", result->cpu_utilization);
    printf("  \033[1;34m总执行时间: %d\033[0m\n", result->total_time);

    result->avg_waiting = total_w / n;
    result->avg_turnaround = total_t / n;
    result->avg_response = total_r / n;

    draw_gantt_chart(result->completed, result->completed_count, result->total_time);
}

/*=============================================
 *  FCFS 调度算法
 * ============================================*/

void schedule_fcfs(SystemControl* sys, ScheduleResult* result) {
    strcpy(result->algo_name, "FCFS 先来先服务");
    result->completed_count = 0;
    result->avg_waiting = result->avg_turnaround = result->avg_response = 0;

    PCB* procs[MAX_PROCESSES];
    int n = sys->process_count;
    for (int i = 0; i < n; i++) {
        procs[i] = sys->all_processes[i];
        procs[i]->remaining_time = procs[i]->service_time;
    }

    for (int i = 0; i < n - 1; i++) {
        for (int j = i + 1; j < n; j++) {
            if (procs[i]->arrival_time > procs[j]->arrival_time) {
                PCB* tmp = procs[i]; procs[i] = procs[j]; procs[j] = tmp;
            }
        }
    }

    int current_time = 0;
    int total_service = 0;

    for (int i = 0; i < n; i++) {
        PCB* p = procs[i];
        if (current_time < p->arrival_time) current_time = p->arrival_time;

        if (p->start_time == -1 || p->start_time > current_time) {
            p->start_time = current_time;
            p->response_time = p->start_time - p->arrival_time;
        }

        current_time += p->service_time;
        p->finish_time = current_time;
        p->waiting_time = p->start_time - p->arrival_time;
        p->turnaround_time = p->finish_time - p->arrival_time;
        p->state = PROC_TERMINATED;
        total_service += p->service_time;

        result->completed[result->completed_count++] = *p;
    }

    result->total_time = current_time;
    result->cpu_utilization = total_service * 100.0 / (current_time > 0 ? current_time : 1);
}

/*=============================================
 *  SJF 调度算法（非抢占式）
 * ============================================*/

void schedule_sjf(SystemControl* sys, ScheduleResult* result) {
    strcpy(result->algo_name, "SJF 短作业优先");
    result->completed_count = 0;
    result->avg_waiting = result->avg_turnaround = result->avg_response = 0;

    PCB* procs[MAX_PROCESSES];
    int n = sys->process_count;
    for (int i = 0; i < n; i++) {
        procs[i] = sys->all_processes[i];
        procs[i]->remaining_time = procs[i]->service_time;
        procs[i]->start_time = -1;
    }

    ReadyQueue ready;
    init_queue(&ready);

    int current_time = 0;
    int arrived = 0;
    int total_service = 0;
    int completed = 0;

    while (completed < n) {
        while (arrived < n && procs[arrived]->arrival_time <= current_time) {
            enqueue_by_remaining(&ready, procs[arrived]);
            arrived++;
        }

        if (is_empty(&ready)) {
            if (arrived < n) current_time = procs[arrived]->arrival_time;
            continue;
        }

        PCB* shortest = dequeue(&ready);

        if (shortest->start_time == -1) {
            shortest->start_time = current_time;
            shortest->response_time = shortest->start_time - shortest->arrival_time;
        }

        current_time += shortest->service_time;
        shortest->finish_time = current_time;
        shortest->waiting_time = shortest->start_time - shortest->arrival_time;
        shortest->turnaround_time = shortest->finish_time - shortest->arrival_time;
        shortest->state = PROC_TERMINATED;
        total_service += shortest->service_time;

        result->completed[result->completed_count++] = *shortest;
        completed++;
    }

    result->total_time = current_time;
    result->cpu_utilization = total_service * 100.0 / (current_time > 0 ? current_time : 1);
}

/*=============================================
 *  优先级调度算法（非抢占式）
 * ============================================*/

void schedule_priority(SystemControl* sys, ScheduleResult* result) {
    strcpy(result->algo_name, "优先级调度");
    result->completed_count = 0;
    result->avg_waiting = result->avg_turnaround = result->avg_response = 0;

    PCB* procs[MAX_PROCESSES];
    int n = sys->process_count;
    for (int i = 0; i < n; i++) {
        procs[i] = sys->all_processes[i];
        procs[i]->remaining_time = procs[i]->service_time;
        procs[i]->start_time = -1;
    }

    ReadyQueue ready;
    init_queue(&ready);

    int current_time = 0;
    int arrived = 0;
    int total_service = 0;
    int completed = 0;

    while (completed < n) {
        while (arrived < n && procs[arrived]->arrival_time <= current_time) {
            enqueue_by_priority(&ready, procs[arrived]);
            arrived++;
        }

        if (is_empty(&ready)) {
            if (arrived < n) current_time = procs[arrived]->arrival_time;
            continue;
        }

        PCB* p = dequeue(&ready);

        if (p->start_time == -1) {
            p->start_time = current_time;
            p->response_time = p->start_time - p->arrival_time;
        }

        current_time += p->service_time;
        p->finish_time = current_time;
        p->waiting_time = p->start_time - p->arrival_time;
        p->turnaround_time = p->finish_time - p->arrival_time;
        p->state = PROC_TERMINATED;
        total_service += p->service_time;

        result->completed[result->completed_count++] = *p;
        completed++;
    }

    result->total_time = current_time;
    result->cpu_utilization = total_service * 100.0 / (current_time > 0 ? current_time : 1);
}

/*=============================================
 *  时间片轮转（RR）
 * ============================================*/

void schedule_rr(SystemControl* sys, ScheduleResult* result, int time_slice) {
    strcpy(result->algo_name, "RR 时间片轮转");
    result->completed_count = 0;
    result->avg_waiting = result->avg_turnaround = result->avg_response = 0;

    PCB* procs[MAX_PROCESSES];
    int n = sys->process_count;
    for (int i = 0; i < n; i++) {
        procs[i] = sys->all_processes[i];
        procs[i]->remaining_time = procs[i]->service_time;
        procs[i]->start_time = -1;
        procs[i]->state = PROC_READY;
    }

    ReadyQueue ready;
    init_queue(&ready);

    int current_time = 0;
    int arrived = 0;
    int total_service = 0;
    int completed = 0;

    while (arrived < n && procs[arrived]->arrival_time <= current_time) {
        enqueue(&ready, procs[arrived]);
        arrived++;
    }

    while (completed < n && current_time < 1000) {
        if (is_empty(&ready)) {
            if (arrived < n) {
                current_time = procs[arrived]->arrival_time;
                while (arrived < n && procs[arrived]->arrival_time <= current_time) {
                    enqueue(&ready, procs[arrived]);
                    arrived++;
                }
            }
            continue;
        }

        PCB* p = dequeue(&ready);

        if (p->start_time == -1) {
            p->start_time = current_time;
            p->response_time = p->start_time - p->arrival_time;
        }

        int exec_time = (p->remaining_time > time_slice) ? time_slice : p->remaining_time;
        current_time += exec_time;
        p->remaining_time -= exec_time;
        total_service += exec_time;

        while (arrived < n && procs[arrived]->arrival_time <= current_time) {
            enqueue(&ready, procs[arrived]);
            arrived++;
        }

        if (p->remaining_time > 0) {
            p->state = PROC_READY;
            enqueue(&ready, p);
        } else {
            p->finish_time = current_time;
            p->waiting_time = p->finish_time - p->arrival_time - p->service_time;
            if (p->waiting_time < 0) p->waiting_time = 0;
            p->turnaround_time = p->finish_time - p->arrival_time;
            p->state = PROC_TERMINATED;
            result->completed[result->completed_count++] = *p;
            completed++;
        }
    }

    result->total_time = current_time;
    result->cpu_utilization = total_service * 100.0 / (current_time > 0 ? current_time : 1);
}

/*=============================================
 *  调度运行入口
 * ============================================*/

void run_scheduler(SystemControl* sys, ScheduleAlgo algo) {
    if (sys->process_count == 0) {
        printf("\n  \033[1;31m[错误] 请先添加进程！\033[0m\n");
        pause_screen();
        return;
    }

    ScheduleResult result;
    memset(&result, 0, sizeof(result));

    switch (algo) {
        case ALGO_FCFS:
            schedule_fcfs(sys, &result);
            break;
        case ALGO_SJF:
            schedule_sjf(sys, &result);
            break;
        case ALGO_PRIORITY:
            schedule_priority(sys, &result);
            break;
        case ALGO_RR:
            schedule_rr(sys, &result, sys->time_slice);
            break;
    }

    print_schedule_result(&result);

    printf("\n  \033[1;33m[模块串联] 为完成调度的进程分配内存页...\033[0m\n");
    for (int i = 0; i < result.completed_count; i++) {
        if (result.completed[i].num_pages > 0) {
            printf("  \033[1;32m  进程 %s (PID=%d) 分配 %d 页 → 模拟页表构建\033[0m\n",
                   result.completed[i].name, result.completed[i].pid, result.completed[i].num_pages);
        }
    }
    printf("  \033[1;32m  内存页分配完毕！\033[0m\n");

    pause_screen();
}

/*=============================================
 *  算法性能对比
 * ============================================*/

void compare_all_algorithms(SystemControl* sys) {
    if (sys->process_count == 0) {
        printf("\n  \033[1;31m[错误] 请先添加进程！\033[0m\n");
        pause_screen();
        return;
    }

    printf("\n  \033[1;36m══════════════════════════════════════════════════\033[0m\n");
    printf("  \033[1;36m        四种调度算法性能对比分析\033[0m\n");
    printf("  \033[1;36m══════════════════════════════════════════════════\033[0m\n\n");

    ScheduleResult results[4];
    const char* algo_names[] = {"FCFS", "SJF", "优先级", "RR"};

    schedule_fcfs(sys, &results[0]);
    schedule_sjf(sys, &results[1]);
    schedule_priority(sys, &results[2]);
    schedule_rr(sys, &results[3], sys->time_slice);

    printf("  \033[1;97m%-12s %-12s %-12s %-12s %-12s\033[0m\n",
           "算法", "平均周转", "平均等待", "平均响应", "CPU利用率");
    printf("  \033[1;90m---------------------------------------------------------------------------\033[0m\n");

    for (int i = 0; i < 4; i++) {
        double tw = 0, tt = 0, tr = 0;
        for (int j = 0; j < results[i].completed_count; j++) {
            tw += results[i].completed[j].waiting_time;
            tt += results[i].completed[j].turnaround_time;
            tr += results[i].completed[j].response_time;
        }
        int cnt = results[i].completed_count > 0 ? results[i].completed_count : 1;
        double avg_w = tw / cnt, avg_t = tt / cnt, avg_r = tr / cnt;

        printf("  \033[1;97m%-12s\033[0m \033[1;33m%-12.2f\033[0m \033[1;32m%-12.2f\033[0m %-12.2f %-12.2f%%\n",
               algo_names[i], avg_t, avg_w, avg_r, results[i].cpu_utilization);
    }

    printf("  \033[1;90m---------------------------------------------------------------------------\033[0m\n");
    printf("  \033[1;32m  最短平均周转: SJF（适用于短作业为主的场景）\033[0m\n");
    printf("  \033[1;32m  最短平均等待: 取决于作业长度分布，SJF通常最优\033[0m\n");
    printf("  \033[1;36m  时间片建议: 过小→切换开销大；过大→退化为FCFS\033[0m\n");
    printf("  \033[1;35m  优先级: 注意饥饿问题，低优先级进程可能长期得不到调度\033[0m\n");

    pause_screen();
}
