"""
os_simulator_gui.py - 操作系统三模块融合模拟器 GUI层
====================================================
基于 tkinter 的可视化界面

四个标签页：
1. 进程调度 - 甘特图可视化
2. 内存管理 - 页框网格可视化
3. 文件系统 - 位示图可视化
4. 算法对比 - 柱状图对比

融合特性：
- 添加进程时自动分配内存页框和工作目录
- 选中进程时显示完整信息（PCB + 页表 + 工作目录）
- 进程终止时自动释放资源
"""

import tkinter as tk
from tkinter import ttk, messagebox, scrolledtext
import sys
import os

# 添加父目录到路径
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from os_simulator_core import (
    SystemState, PCB, ScheduleAlgo, ReplaceAlgo, ScheduleResult,
    ProcessState, MAX_FRAMES, MAX_DISK_BLOCKS
)

# 进程颜色映射
PROCESS_COLORS = [
    "#FF6B6B", "#4ECDC4", "#45B7D1", "#96CEB4", 
    "#FFEAA7", "#DDA0DD", "#98D8C8", "#F7DC6F",
    "#BB8FCE", "#85C1E9", "#F8B500", "#00CED1",
    "#FF7F50", "#9370DB", "#3CB371", "#FF69B4"
]


class OSCoreGUI:
    """操作系统三模块融合模拟器 - 主GUI类"""
    
    def __init__(self, root):
        self.root = root
        self.root.title("操作系统三模块融合模拟器 - OS-Simulator-Unified")
        self.root.geometry("1200x800")
        self.root.minsize(1000, 700)
        
        # 系统状态
        self.system = SystemState()
        self.last_result: ScheduleResult = None
        
        # 配置样式
        self._setup_style()
        
        # 创建界面
        self._create_layout()
        
        # 初始化视图
        self._update_all_views()
    
    def _setup_style(self):
        """配置样式"""
        style = ttk.Style()
        style.theme_use('clam')
        
        # 标签样式
        style.configure("Title.TLabel", font=("Microsoft YaHei", 14, "bold"))
        style.configure("Subtitle.TLabel", font=("Microsoft YaHei", 11, "bold"))
        style.configure("Normal.TLabel", font=("Microsoft YaHei", 9))
        
        # 按钮样式
        style.configure("Action.TButton", font=("Microsoft YaHei", 10), padding=5)
        style.configure("Primary.TButton", font=("Microsoft YaHei", 10, "bold"), padding=5)
        
        # 框架样式
        style.configure("Card.TFrame", background="#f5f5f5", relief="solid", borderwidth=1)
        style.configure("LeftPanel.TFrame", background="#ffffff")
        style.configure("RightPanel.TFrame", background="#fafafa")
    
    def _create_layout(self):
        """创建整体布局"""
        # 标题栏
        header = tk.Frame(self.root, bg="#2C3E50", height=50)
        header.pack(fill=tk.X)
        header.pack_propagate(False)
        
        tk.Label(header, text="操作系统三模块融合模拟器", 
                font=("Microsoft YaHei", 18, "bold"), 
                fg="white", bg="#2C3E50").pack(pady=12)
        
        # 主内容区 - 三个面板
        main_container = tk.Frame(self.root)
        main_container.pack(fill=tk.BOTH, expand=True, padx=10, pady=10)
        
        # 左侧面板 - 进程列表和调度选项
        left_panel = tk.Frame(main_container, width=280, bg="#ffffff")
        left_panel.pack(side=tk.LEFT, fill=tk.Y, padx=(0, 5))
        left_panel.pack_propagate(False)
        self._create_left_panel(left_panel)
        
        # 中间面板 - 主视图（标签页）
        center_panel = tk.Frame(main_container, bg="#ffffff")
        center_panel.pack(side=tk.LEFT, fill=tk.BOTH, expand=True)
        self._create_center_panel(center_panel)
        
        # 右侧面板 - 详情
        right_panel = tk.Frame(main_container, width=320, bg="#fafafa")
        right_panel.pack(side=tk.LEFT, fill=tk.Y, padx=(5, 0))
        right_panel.pack_propagate(False)
        self._create_right_panel(right_panel)
        
        # 底部状态栏
        self._create_statusbar()
    
    def _create_left_panel(self, parent):
        """左侧面板 - 进程列表"""
        # 标题
        tk.Label(parent, text="📋 进程管理", 
                font=("Microsoft YaHei", 12, "bold"), 
                bg="#ffffff").pack(pady=(10, 5))
        
        # 添加进程按钮
        btn_frame = tk.Frame(parent, bg="#ffffff")
        btn_frame.pack(fill=tk.X, padx=10, pady=5)
        
        tk.Button(btn_frame, text="➕ 添加进程", 
                 command=self._show_add_dialog,
                 bg="#27AE60", fg="white", relief="flat",
                 font=("Microsoft YaHei", 10)).pack(side=tk.LEFT, fill=tk.X, expand=True, padx=(0, 3))
        
        tk.Button(btn_frame, text="🗑️ 删除", 
                 command=self._delete_selected_process,
                 bg="#E74C3C", fg="white", relief="flat",
                 font=("Microsoft YaHei", 10)).pack(side=tk.LEFT, fill=tk.X, expand=True, padx=(3, 0))
        
        tk.Button(btn_frame, text="✏️ 编辑", 
                 command=self._edit_selected_process,
                 bg="#3498DB", fg="white", relief="flat",
                 font=("Microsoft YaHei", 10)).pack(side=tk.LEFT, fill=tk.X, expand=True, padx=(3, 0))
        
        # 进程列表
        list_frame = tk.Frame(parent, bg="#ffffff")
        list_frame.pack(fill=tk.BOTH, expand=True, padx=10, pady=5)
        
        tk.Label(list_frame, text="进程列表:", font=("Microsoft YaHei", 10, "bold"), 
                bg="#ffffff").pack(anchor=tk.W)
        
        # 进程列表框
        listbox_frame = tk.Frame(list_frame, bg="#ecf0f1", bd=1, relief="solid")
        listbox_frame.pack(fill=tk.BOTH, expand=True, pady=(5, 0))
        
        self.process_listbox = tk.Listbox(listbox_frame, font=("Consolas", 10),
                                          bg="#ffffff", relief="flat",
                                          selectbackground="#3498DB",
                                          selectforeground="white")
        self.process_listbox.pack(side=tk.LEFT, fill=tk.BOTH, expand=True)
        self.process_listbox.bind("<<ListboxSelect>>", self._on_process_select)
        self.process_listbox.bind("<Double-Button-1>", self._on_process_double_click)   # 双击编辑
        
        scrollbar = tk.Scrollbar(listbox_frame)
        scrollbar.pack(side=tk.RIGHT, fill=tk.Y)
        self.process_listbox.config(yscrollcommand=scrollbar.set)
        scrollbar.config(command=self.process_listbox.yview)
        
        # 调度算法选择
        algo_frame = tk.Frame(parent, bg="#ffffff")
        algo_frame.pack(fill=tk.X, padx=10, pady=(10, 5))
        
        tk.Label(algo_frame, text="⚙️ 调度算法", 
                font=("Microsoft YaHei", 10, "bold"), 
                bg="#ffffff").pack(anchor=tk.W)
        
        self.algo_var = tk.StringVar(value="FCFS")
        algos = [
            ("FCFS 先来先服务", "FCFS"),
            ("SJF 短作业优先", "SJF"),
            ("优先级调度", "PRIORITY"),
            ("RR 时间片轮转", "RR")
        ]
        
        for text, value in algos:
            tk.Radiobutton(algo_frame, text=text, variable=self.algo_var, 
                          value=value, command=self._on_algo_change,
                          bg="#ffffff", font=("Microsoft YaHei", 9),
                          activebackground="#ffffff").pack(anchor=tk.W)
        
        # 时间片设置
        tk.Label(algo_frame, text="时间片(仅RR):", bg="#ffffff", 
                font=("Microsoft YaHei", 9)).pack(anchor=tk.W, pady=(5, 0))
        
        self.timeslice_entry = tk.Entry(algo_frame, width=10, font=("Consolas", 10))
        self.timeslice_entry.insert(0, "4")
        self.timeslice_entry.pack(anchor=tk.W)
        
        # 快速示例数据
        tk.Label(algo_frame, text="📦 快速测试:", 
                font=("Microsoft YaHei", 10, "bold"), 
                bg="#ffffff").pack(anchor=tk.W, pady=(10, 0))
        
        tk.Button(algo_frame, text="加载示例数据", 
                  command=self._load_sample_data,
                  bg="#3498DB", fg="white", relief="flat",
                  font=("Microsoft YaHei", 9)).pack(fill=tk.X, pady=2)
        
        tk.Button(algo_frame, text="🔄 重置系统", 
                  command=self._reset_system,
                  bg="#95A5A6", fg="white", relief="flat",
                  font=("Microsoft YaHei", 9)).pack(fill=tk.X, pady=2)
    
    def _create_center_panel(self, parent):
        """中间面板 - 标签页"""
        # 创建Notebook
        self.notebook = ttk.Notebook(parent)
        self.notebook.pack(fill=tk.BOTH, expand=True)
        
        # 标签页1：进程调度
        self.tab_scheduler = tk.Frame(self.notebook, bg="#ffffff")
        self.notebook.add(self.tab_scheduler, text="📊 进程调度")
        self._create_scheduler_tab()
        
        # 标签页2：内存管理
        self.tab_memory = tk.Frame(self.notebook, bg="#ffffff")
        self.notebook.add(self.tab_memory, text="💾 内存管理")
        self._create_memory_tab()
        
        # 标签页3：文件系统
        self.tab_filesystem = tk.Frame(self.notebook, bg="#ffffff")
        self.notebook.add(self.tab_filesystem, text="📁 文件系统")
        self._create_filesystem_tab()
        
        # 标签页4：算法对比
        self.tab_compare = tk.Frame(self.notebook, bg="#ffffff")
        self.notebook.add(self.tab_compare, text="📈 算法对比")
        self._create_compare_tab()
    
    def _create_scheduler_tab(self):
        """进程调度标签页"""
        # ── 顶部控制按钮栏 ──
        control_frame = tk.Frame(self.tab_scheduler, bg="#ffffff")
        control_frame.pack(fill=tk.X, padx=10, pady=(8, 4))
        
        tk.Button(control_frame, text="▶  运行调度",
                  command=self._run_scheduler,
                  bg="#27AE60", fg="white", relief="flat",
                  font=("Microsoft YaHei", 12, "bold"),
                  padx=20, pady=4).pack(side=tk.LEFT, padx=5)
        
        tk.Button(control_frame, text="对比所有算法",
                  command=self._compare_all_algorithms,
                  bg="#9B59B6", fg="white", relief="flat",
                  font=("Microsoft YaHei", 11),
                  padx=15, pady=4).pack(side=tk.LEFT, padx=5)
        
        self.algo_label = tk.Label(control_frame, text="",
                                   font=("Microsoft YaHei", 11, "bold"),
                                   bg="#ffffff", fg="#2C3E50")
        self.algo_label.pack(side=tk.LEFT, padx=15)
        
        # ── 可拖拽分割面板（竖向，上甘特/下表格）──
        paned = tk.PanedWindow(self.tab_scheduler, orient=tk.VERTICAL,
                               sashwidth=6,        # 分隔条宽度
                               sashrelief="raised", # 分隔条有立体感
                               bg="#BDC3C7",
                               handlesize=12)       # 拖动手柄大小
        paned.pack(fill=tk.BOTH, expand=True, padx=10, pady=(0, 4))
        
        # ── 上半：甘特图面板 ──
        gantt_frame = tk.LabelFrame(paned, text="📊 甘特图",
                                    font=("Microsoft YaHei", 11, "bold"),
                                    bg="#ffffff", padx=4, pady=4)
        
        gantt_scroll_y = tk.Scrollbar(gantt_frame, orient=tk.VERTICAL)
        gantt_scroll_y.pack(side=tk.RIGHT, fill=tk.Y)
        gantt_scroll_x = tk.Scrollbar(gantt_frame, orient=tk.HORIZONTAL)
        gantt_scroll_x.pack(side=tk.BOTTOM, fill=tk.X)
        
        self.gantt_canvas = tk.Canvas(gantt_frame, bg="#F8F9FA",
                                      yscrollcommand=gantt_scroll_y.set,
                                      xscrollcommand=gantt_scroll_x.set)
        self.gantt_canvas.pack(fill=tk.BOTH, expand=True)
        gantt_scroll_y.config(command=self.gantt_canvas.yview)
        gantt_scroll_x.config(command=self.gantt_canvas.xview)
        
        paned.add(gantt_frame, minsize=80, stretch="always")
        
        # ── 下半：结果表格面板 ──
        table_frame = tk.LabelFrame(paned, text="📋 调度结果统计",
                                    font=("Microsoft YaHei", 11, "bold"),
                                    bg="#ffffff", padx=4, pady=4)
        
        cols = ("PID", "名称", "到达", "服务", "优先级", "周转", "等待", "响应")
        self.result_tree = ttk.Treeview(table_frame, columns=cols,
                                         show="headings")
        
        col_widths = {"PID": 45, "名称": 70, "到达": 55, "服务": 55,
                      "优先级": 55, "周转": 65, "等待": 65, "响应": 65}
        for col in cols:
            self.result_tree.heading(col, text=col)
            self.result_tree.column(col, width=col_widths[col], anchor="center",
                                    stretch=True)
        
        tree_scroll_y = tk.Scrollbar(table_frame, orient=tk.VERTICAL,
                                     command=self.result_tree.yview)
        self.result_tree.configure(yscrollcommand=tree_scroll_y.set)
        
        tree_scroll_y.pack(side=tk.RIGHT, fill=tk.Y)
        self.result_tree.pack(fill=tk.BOTH, expand=True)
        
        # 摘要栏（固定在表格面板底部）
        self.stats_label = tk.Label(table_frame, text="",
                                    font=("Microsoft YaHei", 10, "bold"),
                                    bg="#2C3E50", fg="#F0F3F4",
                                    padx=10, pady=3, anchor="w")
        self.stats_label.pack(fill=tk.X, side=tk.BOTTOM)
        
        paned.add(table_frame, minsize=80, stretch="always")
        
        # 设置初始分割位置（在 idle 后设置，等窗口渲染完）
        def _set_sash(*_):
            try:
                total = paned.winfo_height()
                if total > 200:
                    paned.sash_place(0, 0, int(total * 0.58))
            except Exception:
                pass
        paned.bind("<Map>", _set_sash)
        
        # ── 错误/日志显示区域（固定在底部）──
        self.log_frame = tk.Frame(self.tab_scheduler, bg="#ffffff")
        self.log_frame.pack(fill=tk.X, padx=10, pady=(0, 4))
        
        # 标题栏
        log_header = tk.Frame(self.log_frame, bg="#34495E", height=26)
        log_header.pack(fill=tk.X)
        log_header.pack_propagate(False)
        
        tk.Label(log_header, text="📋 运行日志 / 错误信息",
                font=("Microsoft YaHei", 9, "bold"),
                fg="white", bg="#34495E").pack(side=tk.LEFT, padx=8)
        
        tk.Button(log_header, text="清空日志", command=self._clear_log,
                 bg="#5D6D7E", fg="white", relief="flat",
                 font=("Microsoft YaHei", 8), padx=8, pady=0,
                 height=1).pack(side=tk.RIGHT, padx=5, pady=2)
        
        # 日志文本框（只读）
        self.log_text = tk.Text(self.log_frame, font=("Consolas", 9),
                               bg="#1A1A2E", fg="#00FF00",
                               height=5, wrap=tk.WORD,
                               relief="flat", state=tk.DISABLED)
        self.log_text.pack(fill=tk.X)
        
        # 配置标签颜色
        self.log_text.tag_config("error", foreground="#FF6B6B")
        self.log_text.tag_config("warning", foreground="#FFEAA7")
        self.log_text.tag_config("info", foreground="#00CED1")
        self.log_text.tag_config("success", foreground="#00FF00")
        
        # 初始提示
        self._log_message("info", "就绪 - 请添加进程后点击「运行调度」")
    
    def _clear_log(self):
        """清空日志区域"""
        self.log_text.config(state=tk.NORMAL)
        self.log_text.delete("1.0", tk.END)
        self.log_text.config(state=tk.DISABLED)
    
    def _log_message(self, level: str, message: str):
        """向日志区域写入消息"""
        self.log_text.config(state=tk.NORMAL)
        
        # 添加时间戳
        from datetime import datetime
        timestamp = datetime.now().strftime("%H:%M:%S")
        
        icon = {
            "error": "❌",
            "warning": "⚠️",
            "info": "ℹ️",
            "success": "✅"
        }.get(level, "•")
        
        self.log_text.insert(tk.END, f"[{timestamp}] {icon} {message}\n", level)
        
        # 自动滚到最新
        self.log_text.see(tk.END)
        self.log_text.config(state=tk.DISABLED)
    
    def _create_memory_tab(self):
        """内存管理标签页"""
        # 页框可视化
        frames_frame = tk.LabelFrame(self.tab_memory, text="物理内存页框 (64个)", 
                                    font=("Microsoft YaHei", 11, "bold"),
                                    bg="#ffffff", padx=10, pady=10)
        frames_frame.pack(fill=tk.BOTH, expand=True, padx=20, pady=10)
        
        # 页框画布 - 8x8 网格
        self.memory_canvas = tk.Canvas(frames_frame, bg="#ffffff")
        self.memory_canvas.pack(fill=tk.BOTH, expand=True)
        
        # 内存统计
        self.memory_stats_label = tk.Label(self.tab_memory, text="",
                                          font=("Consolas", 10), bg="#ffffff")
        self.memory_stats_label.pack(pady=5)
    
    def _create_filesystem_tab(self):
        """文件系统标签页"""
        # ── 位示图区域（带滚动条，自适应）──
        bitmap_frame = tk.LabelFrame(self.tab_filesystem, text="磁盘位示图 (1024块)",
                                   font=("Microsoft YaHei", 11, "bold"),
                                   bg="#ffffff", padx=5, pady=5)
        bitmap_frame.pack(fill=tk.BOTH, expand=True, padx=10, pady=(8, 4))
        
        # 滚动条
        bmp_scroll_y = tk.Scrollbar(bitmap_frame, orient=tk.VERTICAL)
        bmp_scroll_y.pack(side=tk.RIGHT, fill=tk.Y)
        bmp_scroll_x = tk.Scrollbar(bitmap_frame, orient=tk.HORIZONTAL)
        bmp_scroll_x.pack(side=tk.BOTTOM, fill=tk.X)
        
        self.bitmap_canvas = tk.Canvas(bitmap_frame, bg="#ffffff",
                                       yscrollcommand=bmp_scroll_y.set,
                                       xscrollcommand=bmp_scroll_x.set)
        self.bitmap_canvas.pack(fill=tk.BOTH, expand=True)
        bmp_scroll_y.config(command=self.bitmap_canvas.yview)
        bmp_scroll_x.config(command=self.bitmap_canvas.xview)
        
        # 图例
        legend_frame = tk.Frame(self.tab_filesystem, bg="#ffffff")
        legend_frame.pack(pady=3)
        
        tk.Label(legend_frame, text="■ 空闲", fg="#27AE60", bg="#ffffff",
                font=("Microsoft YaHei", 10)).pack(side=tk.LEFT, padx=10)
        tk.Label(legend_frame, text="■ 已占用", fg="#E74C3C", bg="#ffffff",
                font=("Microsoft YaHei", 10)).pack(side=tk.LEFT, padx=10)
        
        # ── 目录树区域 ──
        tree_frame = tk.LabelFrame(self.tab_filesystem, text="目录结构",
                                 font=("Microsoft YaHei", 11, "bold"),
                                 bg="#ffffff", padx=5, pady=5)
        tree_frame.pack(fill=tk.X, padx=10, pady=(0, 4))
        
        self.dir_tree = ttk.Treeview(tree_frame, height=5)
        self.dir_tree.pack(fill=tk.X)
        
        # 磁盘统计
        self.disk_stats_label = tk.Label(self.tab_filesystem, text="",
                                        font=("Consolas", 10), bg="#ffffff")
        self.disk_stats_label.pack(pady=3)
    
    def _create_compare_tab(self):
        """算法对比标签页"""
        # 对比按钮
        tk.Button(self.tab_compare, text="📊 执行所有算法对比", 
                 command=self._compare_all_algorithms,
                 bg="#3498DB", fg="white", relief="flat",
                 font=("Microsoft YaHei", 12, "bold"),
                 padx=20, pady=10).pack(pady=10)
        
        # 对比表格
        table_frame = tk.Frame(self.tab_compare, bg="#ffffff")
        table_frame.pack(fill=tk.X, padx=20, pady=10)
        
        # 表头
        headers = ["算法", "平均周转", "平均等待", "平均响应", "CPU利用率"]
        widths = [15, 12, 12, 12, 12]
        
        for i, (header, width) in enumerate(zip(headers, widths)):
            tk.Label(table_frame, text=header, font=("Microsoft YaHei", 10, "bold"),
                    bg="#2C3E50", fg="white", width=width).grid(row=0, column=i, sticky="nsew", padx=1, pady=1)
        
        # 数据行
        self.compare_labels = []
        algos = ["FCFS", "SJF", "优先级", "RR"]
        colors = ["#ffffff", "#f8f9fa", "#ffffff", "#f8f9fa"]
        
        for i, (algo, color) in enumerate(zip(algos, colors)):
            row_labels = []
            for j in range(5):
                label = tk.Label(table_frame, text="-", font=("Consolas", 10),
                               bg=color, width=widths[j])
                label.grid(row=i+1, column=j, sticky="nsew", padx=1, pady=1)
                row_labels.append(label)
            self.compare_labels.append(row_labels)
        
        # 置换算法对比
        repl_frame = tk.LabelFrame(self.tab_compare, text="页面置换算法对比", 
                                 font=("Microsoft YaHei", 11, "bold"),
                                 bg="#ffffff", padx=10, pady=10)
        repl_frame.pack(fill=tk.X, padx=20, pady=10)
        
        self.repl_result_label = tk.Label(repl_frame, text="点击上方按钮执行对比",
                                         font=("Microsoft YaHei", 10), bg="#ffffff")
        self.repl_result_label.pack()
    
    def _create_right_panel(self, parent):
        """右侧面板 - 详细信息"""
        # 标题
        tk.Label(parent, text="🔍 详细信息", 
                font=("Microsoft YaHei", 12, "bold"),
                bg="#fafafa").pack(pady=(10, 5))
        
        # 详情文本
        self.detail_text = scrolledtext.ScrolledText(parent, 
                                                     font=("Consolas", 10),
                                                     bg="#2C3E50", fg="#ecf0f1",
                                                     height=20)
        self.detail_text.pack(fill=tk.BOTH, expand=True, padx=10, pady=5)
        self.detail_text.config(state=tk.DISABLED)
        
        # 说明
        tk.Label(parent, text="💡 选择进程查看详情\n或运行调度查看结果",
                font=("Microsoft YaHei", 9),
                bg="#fafafa", fg="#7f8c8d").pack(pady=5)
    
    def _create_statusbar(self):
        """底部状态栏"""
        self.statusbar = tk.Frame(self.root, bg="#34495E", height=30)
        self.statusbar.pack(fill=tk.X, side=tk.BOTTOM)
        self.statusbar.pack_propagate(False)
        
        self.status_label = tk.Label(self.statusbar, text="就绪", 
                                    font=("Consolas", 10),
                                    fg="white", bg="#34495E")
        self.status_label.pack(side=tk.LEFT, padx=10)
        
        self._update_statusbar()
    
    # ==================== 事件处理 ====================
    
    def _show_add_dialog(self):
        """显示添加进程对话框"""
        dialog = tk.Toplevel(self.root)
        dialog.title("添加进程")
        dialog.geometry("350x280")
        dialog.transient(self.root)
        dialog.grab_set()
        
        # 居中
        dialog.update_idletasks()
        x = (dialog.winfo_screenwidth() - 350) // 2
        y = (dialog.winfo_screenheight() - 280) // 2
        dialog.geometry(f"350x280+{x}+{y}")
        
        fields = [
            ("进程名称:", "name", "P"),
            ("到达时间:", "arrival", "0"),
            ("服务时间:", "service", "5"),
            ("优先级(1-10):", "priority", "5"),
            ("内存页数:", "pages", "1")
        ]
        
        entries = {}
        for i, (label, key, default) in enumerate(fields):
            tk.Label(dialog, text=label, font=("Microsoft YaHei", 10)).grid(
                row=i, column=0, sticky=tk.W, padx=10, pady=5)
            entry = tk.Entry(dialog, font=("Consolas", 10), width=20)
            entry.insert(0, default)
            entry.grid(row=i, column=1, padx=10, pady=5)
            entries[key] = entry
        
        def do_add():
            try:
                name = entries["name"].get().strip() or None
                arrival = int(entries["arrival"].get())
                service = int(entries["service"].get())
                priority = int(entries["priority"].get())
                pages = int(entries["pages"].get())
                
                if service <= 0:
                    messagebox.showerror("错误", "服务时间必须大于0")
                    return
                
                self.system.add_process(name, arrival, service, priority, pages)
                self._update_all_views()
                self._set_status(f"✅ 已添加进程")
                dialog.destroy()
                
            except ValueError as e:
                messagebox.showerror("输入错误", "请输入有效的数字")
        
        tk.Button(dialog, text="添加", command=do_add,
                 bg="#27AE60", fg="white", relief="flat",
                 font=("Microsoft YaHei", 11, "bold"),
                 width=10).grid(row=len(fields), column=0, columnspan=2, pady=15)
    
    def _delete_selected_process(self):
        """删除选中的进程"""
        selection = self.process_listbox.curselection()
        if not selection:
            messagebox.showwarning("提示", "请先选择要删除的进程")
            return
        
        idx = selection[0]
        if idx < len(self.system.processes):
            p = self.system.processes[idx]
            self.system.remove_process(p.pid)
            self._update_all_views()
            self._set_status(f"✅ 已删除进程 {p.name}")
    
    def _edit_selected_process(self):
        """编辑按钮触发：打开选中进程的属性窗口"""
        selection = self.process_listbox.curselection()
        if not selection:
            messagebox.showwarning("提示", "请先选择要编辑的进程")
            return
        idx = selection[0]
        if idx < len(self.system.processes):
            self._show_edit_dialog(self.system.processes[idx])
    
    def _on_process_double_click(self, event):
        """双击进程列表项：打开属性编辑窗口"""
        selection = self.process_listbox.curselection()
        if not selection:
            return
        idx = selection[0]
        if idx < len(self.system.processes):
            self._show_edit_dialog(self.system.processes[idx])
    
    def _show_edit_dialog(self, p: PCB):
        """编辑进程属性弹窗，数值预填当前值"""
        dialog = tk.Toplevel(self.root)
        dialog.title(f"编辑进程 - {p.name}")
        dialog.geometry("380x300")
        dialog.transient(self.root)
        dialog.grab_set()
        dialog.resizable(False, False)
        
        # 居中
        dialog.update_idletasks()
        x = (dialog.winfo_screenwidth() - 380) // 2
        y = (dialog.winfo_screenheight() - 300) // 2
        dialog.geometry(f"380x300+{x}+{y}")
        
        # 标题
        header = tk.Frame(dialog, bg="#2C3E50", height=40)
        header.pack(fill=tk.X)
        header.pack_propagate(False)
        tk.Label(header, text=f"✏️ 编辑进程 {p.name}（PID={p.pid}）",
                font=("Microsoft YaHei", 11, "bold"),
                fg="white", bg="#2C3E50").pack(pady=8)
        
        # 字段配置：(标签, key, 当前值, 校验函数)
        fields = [
            ("进程名称:", "name", str(p.name)),
            ("到达时间:", "arrival", str(p.arrival_time)),
            ("服务时间:", "service", str(p.service_time)),
            ("优先级(1-10):", "priority", str(p.priority)),
            ("内存页数:", "pages", str(p.num_pages)),
        ]
        
        entries = {}
        for i, (label, key, val) in enumerate(fields):
            row = tk.Frame(dialog, bg="#ffffff")
            row.pack(fill=tk.X, padx=20, pady=4)
            
            tk.Label(row, text=label, font=("Microsoft YaHei", 10),
                    bg="#ffffff", width=13, anchor="w").pack(side=tk.LEFT)
            
            entry = tk.Entry(row, font=("Consolas", 10), width=18)
            entry.insert(0, val)
            entry.pack(side=tk.LEFT)
            entries[key] = entry
        
        # 说明
        tk.Label(dialog, text="⚠️ 修改服务时间将重置剩余时间",
                font=("Microsoft YaHei", 8), fg="#E74C3C",
                bg="#ffffff").pack(pady=(2, 0))
        
        def do_save():
            try:
                name = entries["name"].get().strip() or p.name
                arrival   = int(entries["arrival"].get())
                service   = int(entries["service"].get())
                priority  = int(entries["priority"].get())
                pages     = int(entries["pages"].get())
                
                if service <= 0:
                    messagebox.showerror("错误", "服务时间必须大于0")
                    return
                if priority < 1 or priority > 10:
                    messagebox.showwarning("提示", "优先级建议在 1~10 之间")
                if pages < 1:
                    messagebox.showerror("错误", "内存页数必须 ≥ 1")
                    return
                
                # 更新 SystemState 中的进程属性
                self.system.update_process(p.pid, name=name, arrival_time=arrival,
                                          service_time=service, priority=priority,
                                          num_pages=pages)
                self._update_all_views()
                self._set_status(f"✅ 已更新进程 {name}")
                dialog.destroy()
                
            except ValueError:
                messagebox.showerror("输入错误", "请输入有效的整数")
        
        # 按钮行
        btn_row = tk.Frame(dialog, bg="#ffffff")
        btn_row.pack(pady=12)
        
        tk.Button(btn_row, text="保存修改", command=do_save,
                 bg="#27AE60", fg="white", relief="flat",
                 font=("Microsoft YaHei", 11, "bold"),
                 width=12, height=2).pack(side=tk.LEFT, padx=8)
        
        tk.Button(btn_row, text="取消", command=dialog.destroy,
                 bg="#95A5A6", fg="white", relief="flat",
                 font=("Microsoft YaHei", 10),
                 width=8, height=2).pack(side=tk.LEFT)
    
    def _on_process_select(self, event):
        """进程列表选择事件"""
        selection = self.process_listbox.curselection()
        if selection:
            idx = selection[0]
            if idx < len(self.system.processes):
                p = self.system.processes[idx]
                self.system.select_process(p.pid)
                self._update_process_detail(p)
                self._highlight_process_on_memory(p.pid)
    
    def _on_algo_change(self):
        """算法选择变更"""
        algo_name = self.algo_var.get()
        self.system.current_algo = ScheduleAlgo[algo_name]
        
        # 显示/隐藏时间片设置
        if algo_name == "RR":
            self.timeslice_entry.config(state="normal")
        else:
            self.timeslice_entry.config(state="disabled")
    
    def _load_sample_data(self):
        """加载示例数据"""
        self.system.reset()
        
        # 添加示例进程
        self.system.add_process("P1", 0, 5, 3, 2)
        self.system.add_process("P2", 1, 3, 1, 1)
        self.system.add_process("P3", 2, 8, 2, 2)
        self.system.add_process("P4", 3, 2, 1, 1)
        self.system.add_process("P5", 4, 4, 4, 1)
        
        self._update_all_views()
        self._set_status("📦 已加载示例数据（5个进程）")
    
    def _reset_system(self):
        """重置系统"""
        if messagebox.askyesno("确认", "确定要重置系统吗？所有数据将被清除。"):
            self.system.reset()
            self._update_all_views()
            self._set_status("🔄 系统已重置")
    
    def _run_scheduler(self):
        """运行调度"""
        self._clear_log()
        self._log_message("info", "=" * 50)
        self._log_message("info", f"开始运行调度 - 算法: {self.algo_var.get()}")
        
        # ── 验证1: 检查是否有进程 ──
        if not self.system.processes:
            self._log_message("error", "错误: 进程列表为空，请先添加进程！")
            messagebox.showwarning("提示", "请先添加进程")
            return
        
        self._log_message("success", f"进程列表验证通过: {len(self.system.processes)} 个进程")
        
        # ── 验证2: 检查时间片设置 ──
        if self.system.current_algo == ScheduleAlgo.RR:
            try:
                time_slice = int(self.timeslice_entry.get())
                if time_slice <= 0:
                    self._log_message("error", "错误: 时间片必须 > 0，已自动设为默认值 4")
                    time_slice = 4
                    self.timeslice_entry.delete(0, tk.END)
                    self.timeslice_entry.insert(0, "4")
                elif time_slice > 100:
                    self._log_message("warning", f"警告: 时间片={time_slice} 较大，可能导致调度过慢")
                self.system.time_slice = time_slice
                self._log_message("info", f"时间片设置: {time_slice}")
            except ValueError:
                self._log_message("error", "错误: 时间片输入无效，已自动设为默认值 4")
                self.system.time_slice = 4
                self.timeslice_entry.delete(0, tk.END)
                self.timeslice_entry.insert(0, "4")
        
        # ── 验证3: 检查进程参数有效性 ──
        errors = []
        warnings = []
        for p in self.system.processes:
            if p.service_time <= 0:
                errors.append(f"PID={p.pid} {p.name}: 服务时间={p.service_time} 必须 > 0")
            if p.arrival_time < 0:
                errors.append(f"PID={p.pid} {p.name}: 到达时间={p.arrival_time} 不能为负数")
            if p.priority < 1 or p.priority > 10:
                warnings.append(f"PID={p.pid} {p.name}: 优先级={p.priority} 超出建议范围(1-10)")
            if p.num_pages <= 0:
                errors.append(f"PID={p.pid} {p.name}: 内存页数={p.num_pages} 必须 > 0")
        
        # 显示进程参数错误
        if errors:
            for err in errors:
                self._log_message("error", err)
            messagebox.showerror("参数错误", f"进程参数存在错误:\n" + "\n".join(errors))
            return
        
        if warnings:
            for warn in warnings:
                self._log_message("warning", warn)
        
        # ── 验证4: 检查内存是否足够 ──
        total_pages = sum(p.num_pages for p in self.system.processes)
        memory_stats = self.system.get_memory_stats()
        if total_pages > memory_stats['total']:
            self._log_message("error", f"内存不足: 进程需要 {total_pages} 页，内存只有 {memory_stats['total']} 页")
            messagebox.showerror("内存不足", f"进程共需要 {total_pages} 页内存，但系统只有 {memory_stats['total']} 页")
            return
        
        self._log_message("success", f"内存检查通过: 进程共需 {total_pages} 页 / 可用 {memory_stats['total']} 页")
        
        # ── 执行调度（带异常捕获）──
        try:
            self._log_message("info", "正在执行调度算法...")
            result = self.system.schedule()
            self.last_result = result
            
            # 检查结果有效性
            if not result.completed:
                self._log_message("error", "调度失败: 没有完成任何进程")
                messagebox.showwarning("调度异常", "调度完成但未产生任何结果")
                return
            
            self._log_message("success", f"调度成功! 完成 {len(result.completed)} 个进程")
            self._log_message("info", f"  - 总执行时间: {result.total_time}")
            self._log_message("info", f"  - 平均周转时间: {result.avg_turnaround:.2f}")
            self._log_message("info", f"  - 平均等待时间: {result.avg_waiting:.2f}")
            self._log_message("info", f"  - CPU利用率: {result.cpu_utilization:.2f}%")
            
            # 检查是否有进程周转时间异常
            for p in result.completed:
                if p.turnaround_time > 1000:
                    self._log_message("warning", f"进程 {p.name}: 周转时间 {p.turnaround_time} 异常大!")
            
            # 更新视图
            self._update_gantt_chart(result)
            self._update_result_text(result)
            self._update_process_detail_after_scheduling()
            self._set_status(f"✅ 调度完成：{result.algo_name}")
            
        except Exception as e:
            import traceback
            error_msg = str(e)
            self._log_message("error", f"调度异常: {error_msg}")
            self._log_message("error", f"详细错误:\n{traceback.format_exc()}")
            messagebox.showerror("调度错误", f"运行调度时发生错误:\n{error_msg}")
            self._set_status(f"❌ 调度失败: {error_msg}")
    
    def _compare_all_algorithms(self):
        """对比所有算法"""
        if not self.system.processes:
            messagebox.showwarning("提示", "请先添加进程")
            return
        
        # 执行所有算法
        results = self.system.get_all_algorithm_results()
        
        # 更新对比表格
        for i, result in enumerate(results):
            self.compare_labels[i][0].config(text=result.algo_name)
            self.compare_labels[i][1].config(text=f"{result.avg_turnaround:.2f}")
            self.compare_labels[i][2].config(text=f"{result.avg_waiting:.2f}")
            self.compare_labels[i][3].config(text=f"{result.avg_response:.2f}")
            self.compare_labels[i][4].config(text=f"{result.cpu_utilization:.1f}%")
        
        # 页面置换对比
        sequence = [1,2,3,4,1,2,5,1,2,3,4,5]
        
        fifo_faults, fifo_hits = self.system.simulate_page_access(sequence, ReplaceAlgo.FIFO)
        lru_faults, lru_hits = self.system.simulate_page_access(sequence, ReplaceAlgo.LRU)
        
        total = len(sequence)
        repl_text = f"访问序列: {sequence}\n"
        repl_text += f"FIFO: 缺页{fifo_faults}次, 命中率{fifo_hits*100/total:.1f}%\n"
        repl_text += f"LRU:  缺页{lru_faults}次, 命中率{lru_hits*100/total:.1f}%"
        
        self.repl_result_label.config(text=repl_text)
        self._set_status("📊 算法对比完成")
    
    # ==================== 更新视图 ====================
    
    def _update_all_views(self):
        """更新所有视图"""
        self._update_process_list()
        self._update_gantt_chart_empty()
        self._update_memory_grid()
        self._update_bitmap()
        self._update_directory_tree()
        self._update_statusbar()
    
    def _update_process_list(self):
        """更新进程列表"""
        self.process_listbox.delete(0, tk.END)
        
        for p in self.system.processes:
            state_icon = {
                ProcessState.NEW: "🆕",
                ProcessState.READY: "⏳",
                ProcessState.RUNNING: "⚡",
                ProcessState.WAITING: "💤",
                ProcessState.TERMINATED: "✅"
            }.get(p.state, "?")
            
            text = f"{state_icon} {p.name} (PID={p.pid}, 到达={p.arrival_time}, 服务={p.service_time})"
            self.process_listbox.insert(tk.END, text)
    
    def _update_process_detail(self, p: PCB):
        """更新进程详情"""
        self.detail_text.config(state=tk.NORMAL)
        self.detail_text.delete("1.0", tk.END)
        
        detail = f"""【进程控制块 (PCB)】
━━━━━━━━━━━━━━━━━━━━━━
进程名: {p.name}
进程号: PID = {p.pid}
状态: {p.state.value}

【调度信息】
到达时间: {p.arrival_time}
服务时间: {p.service_time}
优先级: {p.priority} (1=最高)

【模块融合 - 内存分配】
所需页数: {p.num_pages}
已分配页框: {p.page_table if p.page_table else "无"}
页框数: {len(p.page_table)}

【模块融合 - 工作目录】
工作目录: {p.workdir}
"""
        self.detail_text.insert(tk.END, detail)
        self.detail_text.config(state=tk.DISABLED)
    
    def _update_process_detail_after_scheduling(self):
        """更新调度后的进程详情"""
        if not self.last_result:
            return
        
        self.detail_text.config(state=tk.NORMAL)
        self.detail_text.delete("1.0", tk.END)
        
        detail = f"""【调度结果 - {self.last_result.algo_name}】
━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━

"""
        for p in self.last_result.completed:
            detail += f"""● {p.name}
  周转时间: {p.turnaround_time}
  等待时间: {p.waiting_time}
  响应时间: {p.response_time}
  分配页框: {p.page_table}
  工作目录: {p.workdir}
  
"""
        
        detail += f"""【统计信息】
━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
平均周转时间: {self.last_result.avg_turnaround:.2f}
平均等待时间: {self.last_result.avg_waiting:.2f}
平均响应时间: {self.last_result.avg_response:.2f}
CPU 利用率: {self.last_result.cpu_utilization:.2f}%
总执行时间: {self.last_result.total_time}
"""
        self.detail_text.insert(tk.END, detail)
        self.detail_text.config(state=tk.DISABLED)
    
    def _update_gantt_chart(self, result: ScheduleResult):
        """绘制甘特流图 — 每个进程单独一行（泳道式）"""
        canvas = self.gantt_canvas
        canvas.delete("all")
        
        if not result.completed or not result.timeline:
            return
        
        canvas.update_idletasks()
        canvas_w = canvas.winfo_width()
        if canvas_w < 200:
            canvas_w = 900
        
        # ── 布局参数 ──
        label_w    = 60    # 左侧进程名区宽度
        pad_right  = 30
        bar_h      = 28    # 每行色块高度
        row_gap    = 8     # 行间距
        row_stride = bar_h + row_gap
        top_margin = 30    # 顶部留给时间轴
        bottom_margin = 30
        
        max_time = result.total_time or 1
        
        # 收集参与的进程（保序）
        seen_pids = []
        pid_name = {}
        for seg in result.timeline:
            if seg["pid"] not in seen_pids:
                seen_pids.append(seg["pid"])
                pid_name[seg["pid"]] = seg["name"]
        
        n_rows = len(seen_pids)
        pid_row = {pid: i for i, pid in enumerate(seen_pids)}
        
        # 计算画布总高度
        total_h = top_margin + n_rows * row_stride + bottom_margin
        total_w  = max(canvas_w, label_w + pad_right + max_time * 28 + 20)
        
        # 每单位时间像素（最小 20px，最大撑满画布）
        avail_w = total_w - label_w - pad_right
        ppu = max(20.0, avail_w / max_time)
        # 如果 ppu 很大（进程少时间短），不超过60
        ppu = min(ppu, 60.0)
        # 用ppu重算 total_w
        total_w = int(label_w + pad_right + max_time * ppu + 20)
        
        canvas.config(scrollregion=(0, 0, total_w, total_h))
        
        # ── 绘制顶部时间轴 ──
        axis_y = top_margin - 8
        axis_x0 = label_w
        axis_x1 = label_w + max_time * ppu
        canvas.create_line(axis_x0, axis_y, axis_x1, axis_y, width=2, fill="#2C3E50")
        
        step = max(1, round(max_time / max(1, int(avail_w / 40))))
        tick_times = list(range(0, max_time + 1, step))
        if max_time not in tick_times:
            tick_times.append(max_time)
        
        for t in tick_times:
            tx = label_w + t * ppu
            canvas.create_line(tx, axis_y - 4, tx, axis_y + 4, width=1, fill="#2C3E50")
            canvas.create_text(tx, axis_y - 12, text=str(t),
                               font=("Consolas", 8), fill="#2C3E50", anchor="s")
        
        # ── 绘制行背景和进程名标签 ──
        for i, pid in enumerate(seen_pids):
            row_y = top_margin + i * row_stride
            
            # 行背景（交替）
            bg = "#F0F8FF" if i % 2 == 0 else "#FAFAFA"
            canvas.create_rectangle(0, row_y, total_w, row_y + bar_h,
                                    fill=bg, outline="")
            
            # 行分隔线
            canvas.create_line(0, row_y + bar_h, total_w, row_y + bar_h,
                               fill="#E0E0E0", width=1)
            
            # 进程名标签
            color = PROCESS_COLORS[pid % len(PROCESS_COLORS)]
            canvas.create_rectangle(4, row_y + 2, label_w - 4, row_y + bar_h - 2,
                                    fill=color, outline="", )
            canvas.create_text(label_w // 2, row_y + bar_h // 2,
                               text=pid_name[pid],
                               font=("Microsoft YaHei", 9, "bold"),
                               fill="white")
            
            # 垂直分隔线（名称 | 甘特）
            canvas.create_line(label_w, row_y, label_w, row_y + bar_h,
                               fill="#CCCCCC", width=1)
        
        # ── 绘制时间网格竖线（对应每个刻度）──
        for t in tick_times:
            gx = label_w + t * ppu
            canvas.create_line(gx, top_margin, gx, top_margin + n_rows * row_stride,
                               fill="#DDDDDD", width=1, dash=(2, 4))
        
        # ── 绘制每段色块 ──
        for seg in result.timeline:
            pid   = seg["pid"]
            start = seg["start"]
            end   = seg["end"]
            
            row_i = pid_row[pid]
            row_y = top_margin + row_i * row_stride
            
            x0 = label_w + start * ppu
            x1 = label_w + end   * ppu
            seg_w = x1 - x0
            if seg_w < 1:
                continue
            
            color = PROCESS_COLORS[pid % len(PROCESS_COLORS)]
            
            # 色块（留2px内边距）
            canvas.create_rectangle(x0 + 1, row_y + 2, x1 - 1, row_y + bar_h - 2,
                                    fill=color, outline="white", width=1)
            
            # 时长文字（宽度>20才显示）
            if seg_w > 18:
                duration = end - start
                label_txt = f"{duration}" if seg_w < 35 else f"{start}~{end}"
                canvas.create_text(x0 + seg_w / 2, row_y + bar_h / 2,
                                   text=label_txt,
                                   font=("Consolas", 8, "bold"), fill="white")
            
            # 起始刻度线（每段起始处画一条细线）
            canvas.create_line(x0 + 1, row_y + 2, x0 + 1, row_y + bar_h - 2,
                               fill="white", width=1)
        
        # ── 底部总时间轴（带数字）──
        bottom_y = top_margin + n_rows * row_stride + 8
        canvas.create_line(label_w, bottom_y, label_w + max_time * ppu, bottom_y,
                           width=2, fill="#2C3E50")
        for t in tick_times:
            tx = label_w + t * ppu
            canvas.create_line(tx, bottom_y - 3, tx, bottom_y + 3, fill="#2C3E50")
            canvas.create_text(tx, bottom_y + 12, text=str(t),
                               font=("Consolas", 8), fill="#555555")
    
    def _update_gantt_chart_empty(self):
        """清空甘特图"""
        self.gantt_canvas.delete("all")
        self.gantt_canvas.config(scrollregion=(0, 0, 900, 200))
        self.gantt_canvas.create_text(400, 100, text="点击「运行调度」显示甘特图",
                                     font=("Microsoft YaHei", 12), fill="#95A5A6")
        # 清空结果表格
        for row in self.result_tree.get_children():
            self.result_tree.delete(row)
        self.stats_label.config(text="")
        self.algo_label.config(text="")
    
    def _update_result_text(self, result: ScheduleResult):
        """将调度结果填充到可视化 Treeview 表格"""
        # 更新算法标签
        self.algo_label.config(text=f"算法: {result.algo_name}")
        
        # 清空表格
        for row in self.result_tree.get_children():
            self.result_tree.delete(row)
        
        # 找出最优/最差的周转时间，用于高亮
        if result.completed:
            min_tt = min(p.turnaround_time for p in result.completed)
            max_tt = max(p.turnaround_time for p in result.completed)
        
        for i, p in enumerate(result.completed):
            tag = f"row{i % 2}"
            # 如果周转时间最短，给特殊绿色标签
            if p.turnaround_time == min_tt and len(result.completed) > 1:
                tag = "best"
            elif p.turnaround_time == max_tt and len(result.completed) > 1:
                tag = "worst"
            
            self.result_tree.insert("", "end", tags=(tag,), values=(
                p.pid,
                p.name,
                p.arrival_time,
                p.service_time,
                p.priority,
                p.turnaround_time,
                p.waiting_time,
                p.response_time
            ))
        
        # 配置颜色标签
        self.result_tree.tag_configure("best",  background="#D5F5E3", foreground="#1E8449")
        self.result_tree.tag_configure("worst", background="#FDEDEC", foreground="#922B21")
        self.result_tree.tag_configure("row0",  background="#EBF5FB", foreground="#154360")
        self.result_tree.tag_configure("row1",  background="#FDFEFE", foreground="#2C3E50")
        
        # 统计摘要
        self.stats_label.config(
            text=(f"  平均周转: {result.avg_turnaround:.2f}   "
                  f"平均等待: {result.avg_waiting:.2f}   "
                  f"平均响应: {result.avg_response:.2f}   "
                  f"CPU利用率: {result.cpu_utilization:.2f}%   "
                  f"总时间: {result.total_time}")
        )
    
    def _update_memory_grid(self):
        """更新内存页框网格"""
        canvas = self.memory_canvas
        canvas.delete("all")
        
        # 网格参数
        cols = 8
        rows = 8
        cell_size = 60
        padding = 10
        
        for i, frame in enumerate(self.system.frames):
            row = i // cols
            col = i % cols
            x = padding + col * (cell_size + 5)
            y = padding + row * (cell_size + 5)
            
            # 颜色
            if frame.state == "空闲":
                color = "#27AE60"  # 绿色
                text_color = "#ffffff"
                label = f"F{i}"
            else:
                color = PROCESS_COLORS[frame.pid % len(PROCESS_COLORS)]
                text_color = "#ffffff"
                label = f"P{frame.pid}"
            
            # 绘制方格
            canvas.create_rectangle(x, y, x + cell_size, y + cell_size,
                                  fill=color, outline="#34495E", width=2)
            canvas.create_text(x + cell_size/2, y + cell_size/2 - 8,
                             text=label, font=("Consolas", 10, "bold"),
                             fill=text_color)
            canvas.create_text(x + cell_size/2, y + cell_size/2 + 10,
                             text=f"页{i}", font=("Consolas", 8),
                             fill=text_color)
        
        # 更新统计
        stats = self.system.get_memory_stats()
        self.memory_stats_label.config(
            text=f"内存: 已用 {stats['used']}/{stats['total']} 帧 | "
                 f"空闲 {stats['free']} 帧 | 利用率 {stats['usage_percent']:.1f}%"
        )
    
    def _highlight_process_on_memory(self, pid: int):
        """高亮显示某进程占用的页框"""
        # 重绘内存网格实现高亮
        self._update_memory_grid()
        
        canvas = self.memory_canvas
        cols = 8
        cell_size = 60
        padding = 10
        
        for i, frame in enumerate(self.system.frames):
            if frame.pid == pid:
                row = i // cols
                col = i % cols
                x = padding + col * (cell_size + 5)
                y = padding + row * (cell_size + 5)
                
                # 绘制高亮边框
                canvas.create_rectangle(x - 3, y - 3, x + cell_size + 3, y + cell_size + 3,
                                       outline="#F39C12", width=4)
    
    def _update_bitmap(self):
        """更新位示图 - 绘制全部1024块，带块号标签"""
        canvas = self.bitmap_canvas
        canvas.delete("all")
        
        # 网格参数
        cols = 32               # 每行32块
        rows = 32               # 共32行 → 32×32=1024
        cell_size = 22          # 每格22px
        gap = 1                 # 间隙1px
        pad = 8                 # 边距
        
        total_w = pad * 2 + cols * (cell_size + gap)
        total_h = pad * 2 + rows * (cell_size + gap)
        canvas.config(scrollregion=(0, 0, total_w, total_h))
        
        # 绘制全部1024块
        for i in range(MAX_DISK_BLOCKS):
            row = i // cols
            col = i % cols
            x0 = pad + col * (cell_size + gap)
            y0 = pad + row * (cell_size + gap)
            x1 = x0 + cell_size
            y1 = y0 + cell_size
            
            if self.system.disk_bitmap[i] == 0:
                color = "#27AE60"  # 绿色空闲
            else:
                color = "#E74C3C"  # 红色占用
            
            # 色块
            canvas.create_rectangle(x0, y0, x1, y1,
                                    fill=color, outline="#ffffff", width=1)
            
            # 块号（小字体，仅显示0/100/200...的倍数）
            if i % 100 == 0 or i == MAX_DISK_BLOCKS - 1:
                canvas.create_text(x0 + cell_size / 2, y0 + cell_size / 2,
                                   text=str(i), font=("Consolas", 6),
                                   fill="white" if color == "#E74C3C" else "#1A5276")
        
        # 更新统计
        stats = self.system.get_disk_stats()
        self.disk_stats_label.config(
            text=f"磁盘: 已用 {stats['used']}/{stats['total']} 块 | "
                 f"空闲 {stats['free']} 块 | 利用率 {stats['usage_percent']:.1f}%"
        )
    
    def _update_directory_tree(self):
        """更新目录树"""
        # 清空
        for item in self.dir_tree.get_children():
            self.dir_tree.delete(item)
        
        # 添加根目录
        self.dir_tree.insert("", "end", "root", text="📁 / (根目录)", values=("/", "目录"))
        
        # 添加子目录
        for d in self.system.directories:
            if d.path != "/":
                self.dir_tree.insert("root", "end", d.path, 
                                    text=f"📁 {d.name}", 
                                    values=(d.path, "目录"))
    
    def _update_statusbar(self):
        """更新状态栏"""
        proc_count = len(self.system.processes)
        mem_stats = self.system.get_memory_stats()
        disk_stats = self.system.get_disk_stats()
        
        text = (f"进程: {proc_count} 个 | "
               f"内存: {mem_stats['used']}/{mem_stats['total']} | "
               f"磁盘: {disk_stats['used']}/{disk_stats['total']} | "
               f"算法: {self.system.current_algo.value}")
        
        self.status_label.config(text=text)
    
    def _set_status(self, message: str):
        """设置状态栏消息"""
        self.statusbar.after(3000, lambda: self._update_statusbar())
        self.status_label.config(text=message)


# ==================== 主程序入口 ====================

def main():
    root = tk.Tk()
    app = OSCoreGUI(root)
    root.mainloop()


if __name__ == "__main__":
    main()
