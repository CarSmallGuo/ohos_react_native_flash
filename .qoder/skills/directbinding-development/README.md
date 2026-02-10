# Direct Binding Development Skill

Direct Binding 开发 Skill，提供完整的架构理解、组件开发、调试和优化指南。

## 快速开始

1. 阅读 [SKILL.md](./SKILL.md) 了解整体结构
2. 根据你的需求查看对应的参考文档：
   - 新手入门：[arch-overview.md](references/arch-overview.md)
   - 开发组件：[component-basic-template.md](references/component-basic-template.md)
   - 调试问题：[debug-logging-guide.md](references/debug-logging-guide.md)

## 文档结构

```
directbinding-development/
├── SKILL.md                              # 主入口，包含概述和索引
├── README.md                             # 本文件
└── references/                           # 详细参考文档
    ├── arch-overview.md                  # ✅ 架构全览（必读）
    ├── arch-vs-mounting-manager.md       # TODO: 与 MountingManager 对比
    ├── arch-operation-flow.md            # TODO: 操作流程详解
    ├── arch-layout-sync.md               # TODO: 布局同步机制
    ├── component-basic-template.md       # ✅ 组件开发模板
    ├── component-arkui-node.md           # TODO: ArkUI 节点使用
    ├── component-props-handling.md       # TODO: Props 处理
    ├── component-event-handling.md       # TODO: 事件处理
    ├── component-children-management.md  # TODO: 子节点管理
    ├── layout-constraints.md             # ✅ 布局约束处理
    ├── layout-flex-properties.md         # TODO: Flex 属性应用
    ├── props-update-mechanism.md         # TODO: Props 更新机制
    ├── props-raw-props-parsing.md        # TODO: RawProps 解析
    ├── debug-logging-guide.md            # ✅ 日志调试指南
    ├── debug-common-crashes.md           # TODO: 常见崩溃分析
    ├── debug-layout-issues.md            # TODO: 布局问题排查
    ├── debug-duplicate-operations.md     # ✅ 重复操作诊断
    ├── perf-operation-batching.md        # TODO: 操作批处理优化
    ├── perf-preallocation.md             # TODO: 组件预创建
    └── perf-layout-calculation.md        # TODO: 布局计算优化
```

✅ = 已创建  
TODO = 计划创建

## 已完成的文档

### 核心架构
- **arch-overview.md**: Direct Binding 架构全览，包括层级结构、操作流程、与 MountingManager 的关系

### 组件开发
- **component-basic-template.md**: ComponentInstance 基础开发模板，包含完整示例代码和常见陷阱

### 布局处理
- **layout-constraints.md**: 布局约束和横竖屏处理，包含完整的约束变化流程和反向同步实现

### 调试技巧
- **debug-logging-guide.md**: 日志添加和分析指南，包含日志模式和常见问题诊断
- **debug-duplicate-operations.md**: 重复操作问题诊断和解决方案

## 推荐学习路径

### 路径 1: 架构理解（新手）
1. [arch-overview.md](references/arch-overview.md) - 了解整体架构
2. [debug-logging-guide.md](references/debug-logging-guide.md) - 学习如何添加日志
3. [debug-duplicate-operations.md](references/debug-duplicate-operations.md) - 理解常见问题

### 路径 2: 组件开发（开发者）
1. [arch-overview.md](references/arch-overview.md) - 快速了解架构
2. [component-basic-template.md](references/component-basic-template.md) - 学习组件开发模板
3. [layout-constraints.md](references/layout-constraints.md) - 处理布局相关问题

### 路径 3: 问题排查（调试）
1. [debug-logging-guide.md](references/debug-logging-guide.md) - 添加和分析日志
2. [debug-duplicate-operations.md](references/debug-duplicate-operations.md) - 诊断重复操作
3. [layout-constraints.md](references/layout-constraints.md) - 排查布局问题

## 常见问题

### Q: 如何开始开发支持 Direct Binding 的新组件？
**A**: 参考 [component-basic-template.md](references/component-basic-template.md)，按步骤实现 ComponentInstance。

### Q: 组件被创建两次怎么办？
**A**: 查看 [debug-duplicate-operations.md](references/debug-duplicate-operations.md)，确保禁用了 MountingManager。

### Q: 横竖屏切换后布局错乱？
**A**: 参考 [layout-constraints.md](references/layout-constraints.md)，检查约束变化处理和布局反向同步。

### Q: 如何添加调试日志？
**A**: 查看 [debug-logging-guide.md](references/debug-logging-guide.md) 的日志模式和最佳实践。

### Q: Direct Binding 和 MountingManager 有什么区别？
**A**: 参考 [arch-overview.md](references/arch-overview.md) 的第 5 节"与 MountingManager 的关系"。

## 贡献指南

### 添加新的参考文档

1. 在 `references/` 目录创建新文件
2. 使用 YAML frontmatter 标注 title、impact、tags
3. 按照标准结构编写（参考现有文档）
4. 在 `SKILL.md` 中添加索引链接
5. 更新本 README 的文档列表

### 文档模板

```markdown
---
title: 文档标题
impact: CRITICAL | HIGH | MEDIUM
tags: tag1, tag2, tag3
---

# 文档标题

## Quick Pattern / Quick Command / Quick Reference

快速查找部分

## When to Use

使用场景

## Deep Dive

详细内容

## Common Pitfalls

常见陷阱

## Related Skills

相关文档链接
```

## 参考资源

### 项目文档
- `docs/DirectBinding_ScreenRotation_Handling.md` - 横竖屏处理详细分析
- `docs/direct-binding-appendChild-fix-analysis.md` - appendChild 修复分析
- `docs/direct-binding-vs-mounting-manager.md` - 流程对比
- `docs/FlexNode-Implementation-Plan.md` - FlexNode 实现方案

### 代码位置
- `UIManagerBinding.cpp` - JSI 拦截层
- `DirectNodeManager.cpp` - 核心管理器
- `DirectNodeOpQueue.h` - 操作队列
- `ComponentInstance.h` - 组件实例基类
- `ArkUINode.h` - ArkUI C-API 封装

## License

MIT
