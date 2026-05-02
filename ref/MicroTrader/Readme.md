# MicroTrader

MicroTrader 是一个基于 CTP（Comprehensive Transaction Platform）的期货交易系统，提供完整的期货交易功能，包括行情数据处理、订单管理、风险控制等核心功能。

## 系统架构

系统主要由以下核心模块组成：

### 1. 数据中心 (IDataCenter)
- 负责处理市场数据和交易消息
- 管理交易策略和指标计算
- 提供账户管理功能
- 支持实时交易和回测模式

### 2. 数据模块 (DataModule)
- 处理实时行情数据
- K线数据管理
- Tick数据处理和存储
- 提供多周期数据支持

### 3. 策略框架 (Strategy)
- 提供统一的策略接口
- 支持自定义交易策略
- 订单和持仓管理
- 交易时间管理
- 止损和获利管理

### 4. 风险控制 (Risk)
- 订单风险控制
- 持仓限制
- 交易频率控制
- 资金风险管理

## 主要特性

1. **多样化的数据接入**
   - 支持 TCP 和 UDP 行情数据接入
   - 实时行情处理
   - 历史数据管理

2. **完整的交易功能**
   - 订单管理
   - 持仓管理
   - 成交管理
   - 资金管理

3. **策略开发支持**
   - 提供完整的策略开发框架
   - 支持多种技术指标
   - 灵活的策略参数配置
   - 策略回测能力

4. **风险管理**
   - 预设风险控制参数
   - 实时风险监控
   - 自动风险预警
   - 风险事件处理

## 配置说明

系统配置文件位于 `Config` 目录下：

- `system.ini`: 系统全局配置
- `Accounts.ini`: 账户配置
- `strategy.ini`: 策略配置

## 开发指南

### 创建新策略

1. 继承 `IStrategy` 基类
2. 实现必要的虚函数
3. 在策略工厂中注册新策略
4. 在配置文件中设置策略参数

示例：
```cpp
class MyStrategy : public IStrategy {
public:
    virtual bool Init(CIniFile* pFile, string KeyID) override;
    virtual int Start() override;
    // ... 其他必要函数
};
```

### 数据访问

```cpp
// 获取K线数据
IKLine* kline = pInstrument->GetKLine(PERIOD_M1);  // 1分钟K线
double close = kline->Close[0];  // 最新收盘价

// 获取Tick数据
TickData* tick = pInstrument->GetTickDataByIdx(0);  // 最新Tick
```

### 订单操作

```cpp
// 开仓
OrderSend(symbol, TRADE_TYPE_BUY, price, volume, this, param);

// 平仓
OrderClose(symbol, TRADE_TYPE_BUY, price, volume, this, param);

// 撤单
OrderDelete(pOrder, this, param);
```

## 系统要求

- Windows/Linux 操作系统
- CTP API 支持
- C++ 编译环境

## 目录结构

```
MicroTrader/
├── api/            # CTP API 接口
├── Config/         # 配置文件
├── strategy/       # 策略实现
├── risk/          # 风险控制
├── md/            # 行情数据处理
├── order/         # 订单处理
└── src/           # 核心源代码
```

## 编译说明

使用提供的 Makefile 进行编译：

```bash
make           # 编译所有模块
make clean     # 清理编译文件
```

## 注意事项

1. 使用前请确保正确配置 CTP 账户信息
2. 建议在实盘交易前进行充分的策略回测
3. 请注意设置合适的风险控制参数
4. 定期检查和维护日志文件

## 许可说明

请遵守相关的许可协议和使用条款。在使用本系统进行实盘交易时，请充分注意风险控制。