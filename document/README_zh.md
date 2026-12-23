# VSF 文档向导

## 1. 文档的目录结构

&emsp;&emsp;语言后缀： zh 中文、 en 英文，无后缀为英文。

|名字|作用|
|----|---|
|res|资源文件目录|
|&emsp;image|图片资源目录|
|&emsp;&emsp;xx|特定语言的图片文件|
|src|源代码目录|
|&emsp;xxxx|特定 demo 源代码目录|
|&emsp;&emsp;main.c|主代码|
|&emsp;&emsp;vsf_usr_cfg.h|vsf 配置代码|
|README.md|文档内容，默认为英语版|
|README_xx.md|文档内容，特定语言版|

## 2. 目录
### 2.1 [内核](kernel/README_zh.md)
- [事件驱动](kernel/eda/README_zh.md)
- [独立堆栈线程任务](kernel/thread/README_zh.md)
### 2.2 [组件](component/README_zh.md)
- [块设备 mal](component/mal/README_zh.md)
### 2.3 移植与测试
- [新板/新芯片移植与分级验收指南](board_porting_and_verification_guide.md)
- [外设驱动测试范围选型与逐层验证指南（含 Quint ITF 轨迹重放全解）](hal/peripheral-driver-testing-guide.md)