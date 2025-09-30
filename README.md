# MP4201-SuperCap-Controller-Code-Example

## 项目说明
本项目基于MP4201 EVB与STM32G0系列来进行超级电容充放电测试，基础例程可以见[MP4201-BSP-STM32-Example](https://github.com/LTS-2004/MP4201-BSP-STM32-Example)。  
如果本项目存在bug，请向我提issue，谢谢！

## 需要注意的几个地方
1、MP4201需要至少50ms的初始化时间，建议程序启动时候加一段延迟，否则可能会出现一些特殊问题。   
2、双向建议留至少500ms的换向时间。  
3、如果需要效果更好的读数显示，最好通过线性拟合进行校准操作。  
4、软件iic暂时无法运行