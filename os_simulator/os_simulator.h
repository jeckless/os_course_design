/**
 * os_simulator.h - 操作系统模拟器综合系统公共头文件
 * 包含三个模块共享的所有数据结构和接口定义
 *
 * 三个模块：进程调度 | 内存管理 | 文件系统
 * 数据共享：PCB ↔ 内存页框分配，进程生命周期贯穿三个模块
 */

#ifndef OS_SIMULATOR_H
#define OS_SIMULATOR_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <ctype.h>

/*=============================================
 *  模块一：进程调度 — PCB 与就绪队列
 * ============================================*/

#define MAX_PROCESSES    20      // 最大进程数
#define MAX_READY_QUEUE  100     // 就绪队列最大长度
#define MAX_NAME_LEN     32      // 进程名最大长度

// 进程状态枚举
typedef enum {
    PROC_NEW     = 0,  // 新建态
    PROC_READY   = 1,  // 就绪态
    PROC_RUNNING = 2,  // 运行态
    PROC_WAITING = 3,  // 阻塞态
    PROC_TERMINATED = 4 // 终止态
} ProcessState;

// 进程控制块 (PCB)
typedef struct PCB {
    int  pid;                  // 进程号
    char name[MAX_NAME_LEN];   // 进程名称

    // 调度相关属性
    int  arrival_time;         // 到达时间
    int  service_time;         // 服务时间（需要CPU时间）
    int  priority;             // 优先级（数值越小优先级越高）
    int  remaining_time;       // 剩余服务时间（用于SJF/RR）

    // 内存页分配（模块二共享）
    int  num_pages;            // 占用的物理页数
    int  page_table[8];        // 页表（最多8页，示例值，可调）
    int  page_table_size;      // 页表实际大小

    // 文件系统（模块三共享）
    char workdir[64];          // 进程的当前工作目录路径

    // 调度结果统计
    int  start_time;           // 开始执行时间
    int  finish_time;          // 完成时间
    int  waiting_time;        // 等待时间
    int  turnaround_time;      // 周转时间
    int  response_time;        // 响应时间（首次获得CPU的时间 - 到达时间）

    ProcessState state;        // 当前状态
    struct PCB* next;          // 链表指针
} PCB;

// 调度算法类型
typedef enum {
    ALGO_FCFS       = 0,   // 先来先服务
    ALGO_SJF        = 1,   // 短作业优先
    ALGO_PRIORITY   = 2,   // 优先级调度
    ALGO_RR         = 3    // 时间片轮转
} ScheduleAlgo;

// 就绪队列（通用链表实现）
typedef struct ReadyQueue {
    PCB* head;
    PCB* tail;
    int  size;
} ReadyQueue;

// 调度统计结果
typedef struct ScheduleResult {
    char           algo_name[32];
    double         avg_waiting;
    double         avg_turnaround;
    double         avg_response;
    double         cpu_utilization;
    int            total_time;
    PCB            completed[MAX_PROCESSES];
    int            completed_count;
} ScheduleResult;

/*=============================================
 *  模块二：内存管理 — 页式存储
 * ============================================*/

#define PAGE_SIZE        4        // 每页大小（单位：KB）
#define MAX_PAGES        256     // 最大虚拟页数
#define MAX_FRAMES       64      // 最大物理页框数
#define MAX_VIRTMEM_KB   1024    // 虚拟内存总大小（KB）

// 物理页框状态
typedef enum {
    FRAME_FREE = 0,   // 空闲
    FRAME_USED = 1    // 已占用
} FrameState;

// 物理页框
typedef struct Frame {
    int  frame_id;             // 页框号
    FrameState state;           // 状态
    int  pid;                  // 占用该页框的进程号（-1表示空闲）
    int  page_id;              // 对应的虚页号（-1表示空闲）
    int  last_access_time;      // 最近访问时间（用于LRU）
    int  load_time;            // 调入时间（用于FIFO）
} Frame;

// 页表项
typedef struct PageTableEntry {
    int  valid;                // 有效位（1=在内存，0=不在）
    int  frame_id;             // 对应的物理页框号（-1表示未分配）
    int  dirty;                // 脏位（1=被修改过，需要写回）
    int  referenced;           // 访问位（用于LRU近似）
    int  load_time;            // 调入内存时间
    int  last_access;          // 最近访问时间
} PageTableEntry;

// 进程页表
typedef struct PageTable {
    int  pid;                  // 所属进程号
    int  total_pages;          // 总页数（=进程大小/PAGE_SIZE）
    PageTableEntry entries[MAX_PAGES];
} PageTable;

// 缺页记录
typedef struct PageFaultRecord {
    int  time;                 // 发生时间
    int  pid;                  // 进程号
    int  page_id;              // 访问的虚页号
    int  replaced_page;        // 被置换出的页号（-1表示无置换）
    char algo[16];             // 使用的置换算法
} PageFaultRecord;

// 置换算法类型
typedef enum {
    REPL_FIFO = 0,   // FIFO
    REPL_LRU  = 1    // LRU
} ReplacementAlgo;

// 内存管理统计
typedef struct MemStats {
    int  total_faults;         // 总缺页次数
    int  total_accesses;      // 总访问次数
    double fault_rate;         // 缺页率
    int  disk_writes;          // 磁盘写回次数（脏页置换）
    PageFaultRecord faults[1000];
    int  fault_count;
} MemStats;


/*=============================================
 *  模块三：文件系统 — 虚拟磁盘
 * ============================================*/

#define DISK_BLOCK_SIZE   512       // 磁盘块大小（字节）
#define MAX_DISK_BLOCKS   1024       // 虚拟磁盘总块数
#define MAX_FILE_NAME     32         // 文件名最大长度
#define MAX_PATH_DEPTH    10         // 目录最大深度

// FCB — 文件控制块
typedef struct FCB {
    char     name[MAX_FILE_NAME];    // 文件名
    char     path[128];              // 完整路径
    int      size;                   // 文件大小（字节）
    int      start_block;            // 起始块号（-1表示未分配）
    int      type;                  // 0=文件, 1=目录
    int      parent_block;           // 父目录块号
    time_t   create_time;            // 创建时间
    time_t   modify_time;            // 修改时间
    int      blocks_count;           // 占用块数
    int      is_open;                // 是否已打开
    char     mode[4];                // 打开模式 r/w/a
} FCB;

// 目录项（与FCB共结构，目录块内存储）
typedef FCB DirEntry;

// 位示图（用于磁盘空闲块管理）
typedef struct BitMap {
    unsigned char bits[MAX_DISK_BLOCKS / 8]; // 每块1bit，共1024块
    int  total_blocks;
    int  free_blocks;
    int  used_blocks;
} BitMap;

// FAT表项（文件分配表，用于链式分配）
typedef struct FATEntry {
    int  block_id;      // 块号
    int  next;          // 下一块（-1表示最后一块，-2表示空闲）
} FATEntry;

// 目录缓存（内存中维护的目录树）
typedef struct DirNode {
    char        name[MAX_FILE_NAME];
    char        path[128];
    int         block_id;         // 在磁盘中的目录块号
    int         parent_id;        // 父目录块号
    int         child_count;      // 子项数量
    FCB         children[64];     // 子项（简化实现）
    struct DirNode* parent;
} DirNode;

// 文件系统统计
typedef struct FSStats {
    int  total_files;
    int  total_dirs;
    int  disk_usage;             // 已用块数
    int  disk_free;              // 空闲块数
    double usage_percent;        // 使用率
} FSStats;


/*=============================================
 *  主控层 — 系统全局状态
 * ============================================*/

// 统一内存池（三个模块共享）
typedef struct MemoryPool {
    Frame  frames[MAX_FRAMES];     // 物理页框数组
    int    frame_count;           // 物理页框总数
    int    free_frame_count;      // 空闲页框数
} MemoryPool;

// 系统全局控制块
typedef struct SystemControl {
    // 进程管理
    PCB*     all_processes[MAX_PROCESSES];
    int      process_count;
    int      next_pid;

    // 内存管理
    MemoryPool mem_pool;
    PageTable  page_tables[MAX_PROCESSES];

    // 文件系统
    BitMap    disk_bitmap;
    FATEntry  fat[MAX_DISK_BLOCKS];
    DirNode*  root_dir;          // 根目录（内存中）
    char      current_path[128];

    // 调度算法配置
    ScheduleAlgo current_algo;
    int          time_slice;      // RR时间片大小

    // 置换算法配置
    ReplacementAlgo current_repl;
} SystemControl;


/*=============================================
 *  函数声明 — 公共接口
 * ============================================*/

// --- 工具函数 ---
void  banner(const char* title);
void  pause_screen(void);
void  clear_input_buffer(void);
void  print_separator(void);
char* state_to_string(ProcessState s);
char* time_str(void);

// --- 进程调度模块 ---
void  init_scheduler(void);
void  menu_scheduler(SystemControl* sys);
void  add_process_interactive(SystemControl* sys);
void  view_all_processes(SystemControl* sys);
void  clear_all_processes(SystemControl* sys);
void  run_scheduler(SystemControl* sys, ScheduleAlgo algo);
void  schedule_fcfs(SystemControl* sys, ScheduleResult* result);
void  schedule_sjf(SystemControl* sys, ScheduleResult* result);
void  schedule_priority(SystemControl* sys, ScheduleResult* result);
void  schedule_rr(SystemControl* sys, ScheduleResult* result, int time_slice);
void  print_schedule_result(ScheduleResult* result);
void  draw_gantt_chart(PCB* completed, int count, int total_time);
void  compare_all_algorithms(SystemControl* sys);

// --- 内存管理模块 ---
void  menu_memory(SystemControl* sys);
void  init_memory(SystemControl* sys);
void  simulate_page_access(SystemControl* sys);
void  print_frame_status(SystemControl* sys);
void  print_page_table(PCB* p);
void  page_fault_handler(SystemControl* sys, int pid, int page_id, ReplacementAlgo algo);
void  compare_replacement_algorithms(SystemControl* sys);
void  print_mem_stats(MemStats* stats);

// --- 文件系统模块 ---
void  menu_filesystem(SystemControl* sys);
void  init_filesystem(SystemControl* sys);
void  create_file(SystemControl* sys, const char* path, int size);
void  delete_file(SystemControl* sys, const char* path);
void  read_file(SystemControl* sys, const char* path);
void  write_file(SystemControl* sys, const char* path, const char* content);
void  rename_file(SystemControl* sys, const char* old_path, const char* new_name);
void  move_file(SystemControl* sys, const char* src, const char* dest);
void  list_directory(SystemControl* sys, const char* path);
void  create_directory(SystemControl* sys, const char* path);
void  delete_directory(SystemControl* sys, const char* path);
void  print_bitmap_status(SystemControl* sys);
void  save_filesystem(SystemControl* sys, const char* filename);
void  load_filesystem(SystemControl* sys, const char* filename);
void  print_fs_stats(SystemControl* sys);

// --- 主控菜单 ---
void  menu_main(SystemControl* sys);

// --- 进程管理工具 ---
PCB*  create_pcb(int pid, const char* name, int arrival, int service, int priority, int num_pages);
void  add_process(SystemControl* sys, PCB* p);
void  print_process_header(void);
void  print_process_row(PCB* p);

// --- 就绪队列 ---
void  init_queue(ReadyQueue* q);
int   is_empty(ReadyQueue* q);
void  enqueue(ReadyQueue* q, PCB* p);
PCB*  dequeue(ReadyQueue* q);
void  enqueue_by_remaining(ReadyQueue* q, PCB* p);
void  enqueue_by_priority(ReadyQueue* q, PCB* p);

// --- 调度算法 ---
void  schedule_fcfs(SystemControl* sys, ScheduleResult* result);
void  schedule_sjf(SystemControl* sys, ScheduleResult* result);
void  schedule_priority(SystemControl* sys, ScheduleResult* result);
void  schedule_rr(SystemControl* sys, ScheduleResult* result, int time_slice);
void  run_scheduler(SystemControl* sys, ScheduleAlgo algo);
void  compare_all_algorithms(SystemControl* sys);

// --- 内存置换 ---
int   allocate_pages_for_process(SystemControl* sys, PCB* p, int num_pages);
int   fifo_replace(SystemControl* sys, int new_pid, int new_page_id);
int   lru_replace(SystemControl* sys, int new_pid, int new_page_id);
void  page_fault_handler(SystemControl* sys, int pid, int page_id, ReplacementAlgo algo);
void  compare_replacement_algorithms(SystemControl* sys);
void  print_mem_stats(MemStats* stats);

// --- 文件操作 ---
void  save_filesystem(SystemControl* sys, const char* filename);
void  load_filesystem(SystemControl* sys, const char* filename);
void  print_fs_stats(SystemControl* sys);

#endif // OS_SIMULATOR_H
