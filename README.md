# JNVDES100A VDES 下位机协议栈

本工程基于 `ph1126542159/myiot` 的 CMake、macchina.io EDGE 和 POCO OSP
Bundle 容器搭建，不包含 Web UI、HTTP Server、Web Session、SimpleAuth 或
WebTunnel。七层协议分别编译成可独立替换的 Bundle，相邻层通过 Fast-DDS
`DdsFrame` V2 通信。

## 七个独立 Bundle

| 层 | 源码目录 | Bundle symbolic name | Run level |
|---|---|---|---:|
| MAC | `services/VDESMAC` | `io.jnvdes100a.vdes.mac` | 610 |
| DLS | `services/VDESDLS` | `io.jnvdes100a.vdes.dls` | 620 |
| LME | `services/VDESLME` | `io.jnvdes100a.vdes.lme` | 630 |
| 网络层 | `services/VDESNetwork` | `io.jnvdes100a.vdes.network` | 640 |
| 传输层 | `services/VDESTransport` | `io.jnvdes100a.vdes.transport` | 650 |
| 应用层 | `services/VDESApplication` | `io.jnvdes100a.vdes.application` | 660 |
| 网关层 | `services/VDESGateway` | `io.jnvdes100a.vdes.gateway` | 670 |

公共 DDS 消息、稳定服务接口和共享 DomainParticipant 位于
`services/VDESCommon`。`services/VDESLayers` 是早期空目录，不参与 CMake 构建，
不得继续在其中添加协议实现。

## 当前实现

- 网关：IEC 61162 AIVDM/AIVDO 校验、六位编码和多片组装，以及 ASM/VDE
  二进制入口。
- 应用：ITU-R M.1371-6 AIS 消息 1-28；ITU-R M.2092-2 ASM 消息 0-7。
- 传输：有界分段、乱序重组、重复抑制、超时、ACK/NACK 和重试状态。
- 网络：AIS/ASM/VDE 优先级、信道负载、连续槽选择和拥塞拒绝。
- LME：六张 2250 槽表、预约所有权、超时老化和公告板 Slot Map。
- DLS：AIS FCS-16/位填充、ASM/VDE CRC-32、Link ID `(32,6)` Reed-Muller、
  VDE-TER 表 35-51 消息、公告板、数据会话和资源控制。
- MAC：SOTDMA、ITDMA、RATDMA、FATDMA、CSTDMA，以及公告板 Data/RAC
  槽约束。

更详细的实现边界见 `services/VDES_ARCHITECTURE.md`。

## 编译服务器

工程源码：

```text
/data/petalinux/projects/jnveds
```

使用共享 PetaLinux 2022.1 SDK，不为每个项目复制工具链：

```bash
cd /data/petalinux/projects/jnveds
./scripts/build-petalinux.sh
```

Fast-DDS 依赖固定为 Fast-DDS 2.6.11、Fast-CDR 1.0.28 和
foonathan-memory 0.7-1。CMake 优先复用服务器共享安装：

```text
/data/petalinux/deps/install/fastdds-2.6.11-aarch64
```

共享安装不存在时，`cmake/MyIoTFastDDS.cmake` 会调用
`cmake/MyIoTFastDDSBootstrap.cmake`，依次下载并交叉编译三项依赖。下载源码和
构建缓存只保存在服务器 `/data/petalinux/deps/src` 与
`/data/petalinux/deps/build`，不进入本地工程目录或 Git 仓库。

ARM64 安装产物：

```text
build-petalinux/install
build-petalinux/install/lib/bundles
```

## 验收

```bash
./scripts/test-running-bundles-qemu.sh
```

成功必须同时出现：

```text
VDES_PROTOCOL_CORE_TESTS_PASS
VDES_SEVEN_LAYER_PIPELINE_PASS
VDES_FASTDDS_SMOKE_PASS
VDES_BUNDLE_RUNTIME_PASS active_bundles=7
```

验收覆盖 ARM64 协议算法、AIS/ASM/VDE 七层回环、Fast-DDS 通信和七 Bundle
运行状态。Bundle 产物不等同于真实射频闭环：当前
`vdes.hardware.backend=mock`，完整 XSA 到位后仍需接入 PS/PL 驱动、中断和真实
时隙时钟。

## 替换协议层

替换某层时，新 Bundle 必须保持 `IVdesLayerService`、Fast-DDS V2 数据契约、
symbolic name 和输入输出 Topic 契约。部署目录中同一层只能保留一个版本，替换后
必须重新执行上述四项验收。
