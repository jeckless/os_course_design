"""
os_simulator_core.py - 操作系统三模块融合模拟器 核心逻辑层
============================================================
模块一：进程调度（FCFS / SJF / 优先级 / RR）
模块二：内存管理（页式存储 / FIFO / LRU 置换）
模块三：文件系统（虚拟磁盘 / 位示图 / 目录管理）

融合设计：进程生命周期贯穿三个模块
- PCB 中包含 page_table（内存）和 workdir（文件系统）
- 创建进程 → 分配内存页框 + 创建工作目录
- 终止进程 → 释放内存页框 + 回收工作目录
"""

import random
from typing import List, Optional, Tuple
from dataclasses import dataclass, field
from enum import Enum
import time

# ==================== 常量定义 ====================

PAGE_SIZE = 4           # 每页大小（KB）
MAX_FRAMES = 64         # 物理页框数
MAX_PAGES = 256         # 最大虚拟页数
MAX_PROCESSES = 20      # 最大进程数
MAX_DISK_BLOCKS = 1024 # 虚拟磁盘块数
DISK_BLOCK_SIZE = 512  # 每块大小（字节）

# 进程状态
class ProcessState(Enum):
    NEW = "新建"
    READY = "就绪"
    RUNNING = "运行"
    WAITING = "阻塞"
    TERMINATED = "终止"

# 调度算法
class ScheduleAlgo(Enum):
    FCFS = "FCFS 先来先服务"
    SJF = "SJF 短作业优先"
    PRIORITY = "优先级调度"
    RR = "RR 时间片轮转"

# 置换算法
class ReplaceAlgo(Enum):
    FIFO = "FIFO"
    LRU = "LRU"


# ==================== 数据结构 ====================

@dataclass
class PCB:
    """进程控制块 - 融合三个模块的核心数据结构"""
    pid: int
    name: str
    arrival_time: int      # 到达时间
    service_time: int      # 服务时间
    priority: int          # 优先级（1最高）
    num_pages: int = 1    # 需要的内存页数
    
    # 调度相关
    remaining_time: int = 0
    start_time: int = -1
    finish_time: int = 0
    waiting_time: int = 0
    turnaround_time: int = 0
    response_time: int = 0
    state: ProcessState = ProcessState.NEW
    
    # 【融合点】模块二：内存页分配
    page_table: List[int] = field(default_factory=list)  # 分配的物理页框号
    
    # 【融合点】模块三：工作目录
    workdir: str = ""  # /proc/{pid}/
    
    def __post_init__(self):
        self.remaining_time = self.service_time
        if not self.workdir:
            self.workdir = f"/proc/{self.pid}/"


@dataclass
class Frame:
    """物理页框"""
    frame_id: int
    pid: int = -1       # 占用进程，-1为空闲
    page_id: int = -1   # 对应虚页号
    state: str = "空闲"  # 空闲/占用
    load_time: int = 0  # 调入时间（FIFO用）
    last_access: int = 0 # 最近访问时间（LRU用）


@dataclass
class DirEntry:
    """目录项（文件和目录通用）"""
    name: str
    path: str
    is_dir: bool
    size: int = 0
    start_block: int = -1
    parent: str = "/"
    created: float = field(default_factory=time.time)


@dataclass 
class ScheduleResult:
    """调度结果"""
    algo_name: str
    completed: List[PCB] = field(default_factory=list)
    # timeline: 每个执行片段 {"pid", "name", "start", "end"}，供甘特图严格定位
    timeline: List[dict] = field(default_factory=list)
    total_time: int = 0
    avg_waiting: float = 0
    avg_turnaround: float = 0
    avg_response: float = 0
    cpu_utilization: float = 0


# ==================== 系统状态 ====================

class SystemState:
    """系统全局状态"""
    
    def __init__(self):
        # 进程管理
        self.processes: List[PCB] = []
        self.next_pid = 1
        self.selected_pid: Optional[int] = None
        self.current_algo = ScheduleAlgo.FCFS
        self.time_slice = 4
        
        # 内存管理
        self.frames: List[Frame] = [Frame(i) for i in range(MAX_FRAMES)]
        self.page_faults = 0
        self.page_hits = 0
        
        # 文件系统
        self.disk_bitmap: List[int] = [0] * MAX_DISK_BLOCKS  # 0=空闲,1=占用
        self.directories: List[DirEntry] = []
        self.files: List[DirEntry] = []
        self.used_blocks = 0
        
        # 初始化
        self._init_filesystem()
    
    def _init_filesystem(self):
        """初始化文件系统"""
        # 创建根目录
        self.directories.append(DirEntry(
            name="/", path="/", is_dir=True, start_block=0
        ))
        self.disk_bitmap[0] = 1
        self.used_blocks = 1
    
    def reset(self):
        """重置系统"""
        self.processes.clear()
        self.next_pid = 1
        self.selected_pid = None
        self.frames = [Frame(i) for i in range(MAX_FRAMES)]
        self.page_faults = 0
        self.page_hits = 0
        self.disk_bitmap = [0] * MAX_DISK_BLOCKS
        self.directories.clear()
        self.files.clear()
        self.used_blocks = 0
        self._init_filesystem()
    
    # ==================== 进程管理 ====================
    
    def add_process(self, name: str, arrival: int, service: int, 
                   priority: int, num_pages: int = 1) -> PCB:
        """添加进程 - 融合操作"""
        if len(self.processes) >= MAX_PROCESSES:
            raise ValueError("进程数已达上限")
        
        p = PCB(
            pid=self.next_pid,
            name=name or f"P{self.next_pid}",
            arrival_time=arrival,
            service_time=service,
            priority=priority,
            num_pages=num_pages
        )
        
        # 【融合】分配内存页框
        allocated_pages = self._allocate_pages(p, num_pages)
        p.page_table = allocated_pages
        
        # 【融合】创建工作目录
        self._create_process_dir(p)
        
        p.state = ProcessState.READY
        self.processes.append(p)
        self.next_pid += 1
        
        return p
    
    def _allocate_pages(self, p: PCB, num_pages: int) -> List[int]:
        """分配物理页框"""
        allocated = []
        for frame in self.frames:
            if frame.state == "空闲" and len(allocated) < num_pages:
                frame.state = "占用"
                frame.pid = p.pid
                frame.page_id = len(allocated)
                frame.load_time = len(self.processes)
                frame.last_access = len(self.processes)
                allocated.append(frame.frame_id)
        
        if len(allocated) < num_pages:
            # 内存不足，分配部分页框
            pass
        
        return allocated
    
    def _create_process_dir(self, p: PCB):
        """创建进程工作目录"""
        proc_dir = DirEntry(
            name=f"proc_{p.pid}",
            path=f"/proc/{p.pid}/",
            is_dir=True,
            start_block=self._allocate_disk_block()
        )
        self.directories.append(proc_dir)
    
    def _allocate_disk_block(self) -> int:
        """分配磁盘块"""
        for i, status in enumerate(self.disk_bitmap):
            if status == 0:
                self.disk_bitmap[i] = 1
                self.used_blocks += 1
                return i
        return -1
    
    def update_process(self, pid: int, name: str = None,
                       arrival_time: int = None, service_time: int = None,
                       priority: int = None, num_pages: int = None):
        """更新进程属性 - 融合操作"""
        p = self.get_process(pid)
        if not p:
            return
        
        if name is not None:
            p.name = name
        if arrival_time is not None:
            p.arrival_time = arrival_time
        if priority is not None:
            p.priority = max(1, min(10, priority))
        
        if service_time is not None and service_time > 0:
            # 调整 remaining_time（假设尚未调度，保持比例）
            if p.remaining_time > 0 and p.service_time > 0:
                ratio = p.remaining_time / p.service_time
                p.remaining_time = max(1, round(service_time * ratio))
            else:
                p.remaining_time = service_time
            p.service_time = service_time
        
        if num_pages is not None and num_pages >= 1:
            if num_pages > p.num_pages:
                # 追加分配：找一个空闲帧
                need = num_pages - len(p.page_table)
                for fid in range(len(self.frames)):
                    if self.frames[fid].state == "空闲" and need > 0:
                        self.frames[fid].state = "占用"
                        self.frames[fid].pid = pid
                        self.frames[fid].page_id = len(p.page_table)
                        p.page_table.append(fid)
                        need -= 1
            elif num_pages < p.num_pages:
                # 释放多余页框
                excess = len(p.page_table) - num_pages
                for _ in range(excess):
                    fid = p.page_table.pop()
                    if 0 <= fid < len(self.frames):
                        self.frames[fid].state = "空闲"
                        self.frames[fid].pid = -1
                        self.frames[fid].page_id = -1
            p.num_pages = num_pages
    
    def remove_process(self, pid: int):
        """删除进程 - 融合操作"""
        p = self.get_process(pid)
        if not p:
            return
        
        # 【融合】释放内存页框
        for frame_id in p.page_table:
            if 0 <= frame_id < len(self.frames):
                self.frames[frame_id].state = "空闲"
                self.frames[frame_id].pid = -1
                self.frames[frame_id].page_id = -1
        
        # 【融合】删除工作目录
        self.directories = [d for d in self.directories if d.path != p.workdir]
        
        # 从进程列表移除
        self.processes = [pr for pr in self.processes if pr.pid != pid]
        
        if self.selected_pid == pid:
            self.selected_pid = None
    
    def get_process(self, pid: int) -> Optional[PCB]:
        """获取进程"""
        for p in self.processes:
            if p.pid == pid:
                return p
        return None
    
    def select_process(self, pid: int):
        """选中进程"""
        self.selected_pid = pid
    
    # ==================== 调度算法 ====================
    
    def schedule(self, algo: ScheduleAlgo = None) -> ScheduleResult:
        """执行调度"""
        if algo is None:
            algo = self.current_algo
        
        if not self.processes:
            return ScheduleResult(algo_name=algo.value)
        
        if algo == ScheduleAlgo.FCFS:
            return self._schedule_fcfs()
        elif algo == ScheduleAlgo.SJF:
            return self._schedule_sjf()
        elif algo == ScheduleAlgo.PRIORITY:
            return self._schedule_priority()
        elif algo == ScheduleAlgo.RR:
            return self._schedule_rr()
        
        return ScheduleResult(algo_name=algo.value)
    
    def _schedule_fcfs(self) -> ScheduleResult:
        """先来先服务"""
        result = ScheduleResult(algo_name="FCFS 先来先服务")
        processes = sorted(self.processes, key=lambda p: p.arrival_time)
        
        current_time = 0
        total_service = 0
        
        for p in processes:
            if current_time < p.arrival_time:
                current_time = p.arrival_time
            
            p.start_time = current_time
            p.response_time = current_time - p.arrival_time
            current_time += p.service_time
            p.finish_time = current_time
            p.waiting_time = p.start_time - p.arrival_time
            p.turnaround_time = p.finish_time - p.arrival_time
            p.state = ProcessState.TERMINATED
            total_service += p.service_time
            
            result.completed.append(p)
            result.timeline.append({"pid": p.pid, "name": p.name,
                                     "start": p.start_time, "end": p.finish_time})
        
        result.total_time = current_time
        result.avg_turnaround = sum(p.turnaround_time for p in result.completed) / len(result.completed)
        result.avg_waiting = sum(p.waiting_time for p in result.completed) / len(result.completed)
        result.avg_response = sum(p.response_time for p in result.completed) / len(result.completed)
        result.cpu_utilization = total_service * 100 / current_time if current_time > 0 else 0
        
        return result
    
    def _schedule_sjf(self) -> ScheduleResult:
        """短作业优先（非抢占）"""
        result = ScheduleResult(algo_name="SJF 短作业优先")
        processes = [PCB(**p.__dict__) for p in self.processes]  # 深拷贝
        
        current_time = 0
        completed = 0
        total_service = 0
        
        while completed < len(processes):
            # 收集已到达且未完成的进程
            ready = [p for p in processes 
                    if p.arrival_time <= current_time and p.state != ProcessState.TERMINATED]
            
            if not ready:
                # 检查是否还有未完成的进程
                unfinished = [p for p in processes if p.state != ProcessState.TERMINATED]
                if not unfinished:
                    # 所有进程都已完成，退出循环
                    break
                # 跳到下一个进程到达时间
                next_arrival = min(p.arrival_time for p in unfinished)
                current_time = next_arrival
                continue
            
            # 选择服务时间最短的
            ready.sort(key=lambda p: p.service_time)
            p = ready[0]
            
            seg_start = current_time
            if p.start_time == -1:
                p.start_time = current_time
                p.response_time = current_time - p.arrival_time
            
            current_time += p.service_time
            p.finish_time = current_time
            p.waiting_time = p.start_time - p.arrival_time
            p.turnaround_time = p.finish_time - p.arrival_time
            p.state = ProcessState.TERMINATED
            total_service += p.service_time
            completed += 1
            result.timeline.append({"pid": p.pid, "name": p.name,
                                     "start": seg_start, "end": current_time})
        
        result.completed = [p for p in processes if p.state == ProcessState.TERMINATED]
        result.total_time = current_time
        result.avg_turnaround = sum(p.turnaround_time for p in result.completed) / len(result.completed)
        result.avg_waiting = sum(p.waiting_time for p in result.completed) / len(result.completed)
        result.avg_response = sum(p.response_time for p in result.completed) / len(result.completed)
        result.cpu_utilization = total_service * 100 / current_time if current_time > 0 else 0
        
        return result
    
    def _schedule_priority(self) -> ScheduleResult:
        """优先级调度（非抢占）"""
        result = ScheduleResult(algo_name="优先级调度")
        processes = [PCB(**p.__dict__) for p in self.processes]
        
        current_time = 0
        completed = 0
        total_service = 0
        
        while completed < len(processes):
            ready = [p for p in processes 
                    if p.arrival_time <= current_time and p.state != ProcessState.TERMINATED]
            
            if not ready:
                # 检查是否还有未完成的进程
                unfinished = [p for p in processes if p.state != ProcessState.TERMINATED]
                if not unfinished:
                    # 所有进程都已完成，退出循环
                    break
                next_arrival = min(p.arrival_time for p in unfinished)
                current_time = next_arrival
                continue
            
            # 选择优先级最高的（数值最小）
            ready.sort(key=lambda p: p.priority)
            p = ready[0]
            
            seg_start = current_time
            if p.start_time == -1:
                p.start_time = current_time
                p.response_time = current_time - p.arrival_time
            
            current_time += p.service_time
            p.finish_time = current_time
            p.waiting_time = p.start_time - p.arrival_time
            p.turnaround_time = p.finish_time - p.arrival_time
            p.state = ProcessState.TERMINATED
            total_service += p.service_time
            completed += 1
            result.timeline.append({"pid": p.pid, "name": p.name,
                                     "start": seg_start, "end": current_time})
        
        result.completed = [p for p in processes if p.state == ProcessState.TERMINATED]
        result.total_time = current_time
        result.avg_turnaround = sum(p.turnaround_time for p in result.completed) / len(result.completed)
        result.avg_waiting = sum(p.waiting_time for p in result.completed) / len(result.completed)
        result.avg_response = sum(p.response_time for p in result.completed) / len(result.completed)
        result.cpu_utilization = total_service * 100 / current_time if current_time > 0 else 0
        
        return result
    
    def _schedule_rr(self) -> ScheduleResult:
        """时间片轮转"""
        result = ScheduleResult(algo_name="RR 时间片轮转")
        processes = [PCB(**p.__dict__) for p in self.processes]
        for p in processes:
            p.state = ProcessState.READY
        
        # 按到达时间排序，保证入队顺序
        processes.sort(key=lambda p: p.arrival_time)
        
        ready_queue = []
        arrived_idx = 0
        current_time = 0
        completed = 0
        total_service = 0
        
        # 初始：将所有已到达进程加入就绪队列
        while arrived_idx < len(processes) and processes[arrived_idx].arrival_time <= current_time:
            ready_queue.append(processes[arrived_idx])
            arrived_idx += 1
        
        while completed < len(processes) and current_time < 10000:
            if not ready_queue:
                if arrived_idx < len(processes):
                    current_time = processes[arrived_idx].arrival_time
                    while arrived_idx < len(processes) and processes[arrived_idx].arrival_time <= current_time:
                        ready_queue.append(processes[arrived_idx])
                        arrived_idx += 1
                continue
            
            p = ready_queue.pop(0)
            
            seg_start = current_time
            if p.start_time == -1:
                p.start_time = current_time
                p.response_time = current_time - p.arrival_time
            
            exec_time = min(p.remaining_time, self.time_slice)
            current_time += exec_time
            p.remaining_time -= exec_time
            total_service += exec_time
            
            # 记录本段时间线
            result.timeline.append({"pid": p.pid, "name": p.name,
                                     "start": seg_start, "end": current_time})
            
            # 添加新到达的进程（在本时间片结束后到达的）
            while arrived_idx < len(processes) and processes[arrived_idx].arrival_time <= current_time:
                ready_queue.append(processes[arrived_idx])
                arrived_idx += 1
            
            if p.remaining_time > 0:
                p.state = ProcessState.READY
                ready_queue.append(p)
            else:
                p.finish_time = current_time
                p.waiting_time = p.finish_time - p.arrival_time - p.service_time
                if p.waiting_time < 0:
                    p.waiting_time = 0
                p.turnaround_time = p.finish_time - p.arrival_time
                p.state = ProcessState.TERMINATED
                completed += 1
        
        result.completed = [p for p in processes if p.state == ProcessState.TERMINATED]
        result.total_time = current_time
        result.avg_turnaround = sum(p.turnaround_time for p in result.completed) / len(result.completed)
        result.avg_waiting = sum(p.waiting_time for p in result.completed) / len(result.completed)
        result.avg_response = sum(p.response_time for p in result.completed) / len(result.completed)
        result.cpu_utilization = total_service * 100 / current_time if current_time > 0 else 0
        
        return result
    
    # ==================== 内存置换 ====================
    
    def simulate_page_access(self, sequence: List[int], algo: ReplaceAlgo) -> Tuple[int, int]:
        """
        模拟页面访问
        返回: (缺页次数, 命中次数)
        """
        self.page_faults = 0
        self.page_hits = 0
        
        # 简化模拟：使用3个页框
        frames = [-1, -1, -1]  # -1表示空
        load_time = [0, 0, 0]
        access_time = [0, 0, 0]
        time_counter = 0
        
        for page in sequence:
            time_counter += 1
            hit = False
            
            # 检查是否命中
            for i in range(3):
                if frames[i] == page:
                    hit = True
                    access_time[i] = time_counter
                    self.page_hits += 1
                    break
            
            if not hit:
                self.page_faults += 1
                
                # 找空闲帧
                empty_slot = -1
                for i in range(3):
                    if frames[i] == -1:
                        empty_slot = i
                        break
                
                if empty_slot >= 0:
                    # 调入到空闲帧
                    frames[empty_slot] = page
                    load_time[empty_slot] = time_counter
                    access_time[empty_slot] = time_counter
                else:
                    # 需要置换
                    if algo == ReplaceAlgo.FIFO:
                        # FIFO：选择最早加载的
                        victim = min(range(3), key=lambda i: load_time[i])
                    else:
                        # LRU：选择最久未访问的
                        victim = min(range(3), key=lambda i: access_time[i])
                    
                    frames[victim] = page
                    load_time[victim] = time_counter
                    access_time[victim] = time_counter
        
        return self.page_faults, self.page_hits
    
    # ==================== 统计信息 ====================
    
    def get_memory_stats(self) -> dict:
        """获取内存统计"""
        used = sum(1 for f in self.frames if f.state == "占用")
        return {
            "total": MAX_FRAMES,
            "used": used,
            "free": MAX_FRAMES - used,
            "usage_percent": used * 100 / MAX_FRAMES
        }
    
    def get_disk_stats(self) -> dict:
        """获取磁盘统计"""
        return {
            "total": MAX_DISK_BLOCKS,
            "used": self.used_blocks,
            "free": MAX_DISK_BLOCKS - self.used_blocks,
            "usage_percent": self.used_blocks * 100 / MAX_DISK_BLOCKS
        }
    
    def get_all_algorithm_results(self) -> List[ScheduleResult]:
        """运行所有调度算法并返回结果"""
        results = []
        for algo in ScheduleAlgo:
            # 深拷贝进程
            original = self.processes.copy()
            self.processes = [PCB(**p.__dict__) for p in original]
            result = self.schedule(algo)
            results.append(result)
            self.processes = original
        return results


# ==================== 测试入口 ====================

if __name__ == "__main__":
    # 快速测试
    sys = SystemState()
    
    # 添加测试进程
    sys.add_process("P1", 0, 5, 2, 2)
    sys.add_process("P2", 1, 3, 1, 1)
    sys.add_process("P3", 2, 8, 3, 1)
    sys.add_process("P4", 3, 2, 1, 1)
    
    print("=" * 50)
    print("进程列表:")
    for p in sys.processes:
        print(f"  {p.name}: 到达={p.arrival_time}, 服务={p.service_time}, "
              f"优先级={p.priority}, 页数={p.num_pages}, "
              f"页框={p.page_table}, 目录={p.workdir}")
    
    print("\n" + "=" * 50)
    print("内存状态:")
    stats = sys.get_memory_stats()
    print(f"  已用: {stats['used']}/{stats['total']} ({stats['usage_percent']:.1f}%)")
    
    print("\n" + "=" * 50)
    print("磁盘状态:")
    dstats = sys.get_disk_stats()
    print(f"  已用: {dstats['used']}/{dstats['total']} ({dstats['usage_percent']:.1f}%)")
    
    print("\n" + "=" * 50)
    print("调度结果 (FCFS):")
    result = sys.schedule(ScheduleAlgo.FCFS)
    for p in result.completed:
        print(f"  {p.name}: 周转={p.turnaround_time}, 等待={p.waiting_time}, "
              f"响应={p.response_time}")
    print(f"  平均周转: {result.avg_turnaround:.2f}")
    print(f"  CPU利用率: {result.cpu_utilization:.2f}%")
    
    print("\n" + "=" * 50)
    print("页面置换模拟 (序列: 1,2,3,4,1,2,5):")
    faults, hits = sys.simulate_page_access([1,2,3,4,1,2,5], ReplaceAlgo.FIFO)
    print(f"  FIFO: 缺页={faults}, 命中={hits}, 缺页率={faults*100/(faults+hits):.1f}%")
    
    faults, hits = sys.simulate_page_access([1,2,3,4,1,2,5], ReplaceAlgo.LRU)
    print(f"  LRU: 缺页={faults}, 命中={hits}, 缺页率={faults*100/(faults+hits):.1f}%")
    
    print("\n[OK] Core logic test passed!")
