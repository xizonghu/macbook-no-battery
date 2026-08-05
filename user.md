关闭 BD_PROCHOT 或修改 XCPM 只能影响部分 CPU 限速路径，无法可靠阻止 T2/SMC 触发 kernel_task

• # VoltageShift 操作指南

  ## 使用条件

  - 仅支持 Intel Mac，Apple Silicon 不支持。
  - 主要面向 Haswell 及之后的 Intel CPU。
  - 若 info 显示 OC_Locked，固件已锁定降压，但通常仍可关闭 Turbo 或调整功耗限制。
  - 使用未签名 kext 需要降低 SIP 防护，会削弱系统安全性。
  - 参数过低可能导致死机、无法启动甚至硬件损坏。

  ## 系统准备

  README 要求进入恢复模式，打开终端并执行：
  csrutil enable --without kext

  重启后，可检查 SIP 状态：

  csrutil status

  Big Sur 首次加载 kext 时，还需要在“系统设置/系统偏好设置 → 隐私与安全性”中允许该内
  核扩展，然后重启。

  这些说明主要针对旧版 macOS；新系统可能已经不再接受这种 SIP 配置或传统 kext。

  ## 首次检查

  进入包含两个产物的目录：

  sudo chown -R root:wheel VoltageShift.kext
  ./voltageshift info

  info 显示当前电压偏移、频率、温度、功耗、Turbo 和 OC 锁定状态。

  持续监控：

  ./voltageshift mon

  按 Ctrl+C 退出。


