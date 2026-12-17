# OS Lab4
操作系统第四次实验****

## Pintos Project 2

源码来自本次上传的 `pintos.tar.gz`。课程测试和评分脚本保持原样。
以下命令从仓库的 `OS-Lab4` 目录执行。

### Ubuntu 24.04 / WSL

```bash
sudo apt update
sudo apt install build-essential gcc-multilib perl qemu-system-x86
export PATH="$PWD/pintos/src/utils:$PATH"
make -C pintos/src/userprog -j4 check
```

### Debian 13 amd64 云环境

```bash
bash setup-cloud.sh
export PATH="$PWD/.local:$PWD/pintos/src/utils:$PATH"
make -C pintos/src/userprog -j4 check
```

云端脚本按 qemu.sha256 校验 Debian 软件包并解压到本目录的 .local 中。
重新打开终端后需要再次执行对应的 export。要从头复测，先运行
`make -C pintos/src/userprog clean`。测试明细位于
`pintos/src/userprog/build/results`，每个用例的控制台输出和判定分别保存在
build/tests 下的 .output 和 .result 文件中。

### 实现与测试对应关系

- args 系列检查 process.c 构造的用户栈。字符串按地址递减存放，指针按原参数顺序排列，末尾补空指针，再压入 argv、argc 和假返回地址。
- sc、bad 和各类边界用例检查 syscall.c 对调用号、参数、字符串及缓冲区的逐页验证。read 的目的页还必须可写。非法访问由当前进程以 -1 退出。
- exec、wait、multi 检查加载与退出的两次同步。父子进程各持有一份状态引用，最后退出或等待的一方释放记录。等待前从子进程链表摘除记录，避免重复等待。
- 文件调用使用进程私有的描述符表，0 和 1 留给标准输入输出。退出时回收所有打开的文件和表页。multi-oom 会重复耗尽内存，检查资源能否回收。
- rox 用例依赖可执行文件在运行期间保持打开并禁止写入。filesys/base 的并发用例依赖文件系统锁，父进程等待子进程时不持有该锁。
