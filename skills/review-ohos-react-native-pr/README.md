# review-ohos-react-native-pr

用于审查 GitCode 平台上 `ohos_react_native` 仓库 Pull Request 的 AI 助手技能。

## 功能特性

- 📊 **深度代码审查**：结合代码上下文（包括整个文件甚至跨文件的函数调用关系）进行逻辑检视
- 🎯 **框架机制理解**：同时考虑 React Native 框架机制和 HarmonyOS 系统机制
- 🔍 **高质量评论**：避免泛泛的编码规范类意见，聚焦逻辑正确性、架构设计、性能问题
- 📝 **自动提交**：自动将审查评论提交到 GitCode PR

## 使用方法

### 基本用法

当用户请求审查 `ohos_react_native` 仓库的 PR 时，此 skill 会自动激活：

```
请 review：https://gitcode.com/openharmony-sig/ohos_react_native/pull/2409
```

### 审查流程

1. **获取 PR 信息**：从 GitCode API 获取 PR 的文件变更和详情
2. **拉取完整代码**：获取修改后文件的完整内容，用于上下文分析
3. **执行代码审查**：
   - 代码上下文分析（函数、类、模块）
   - 跨文件调用关系分析
   - RN 框架机制检查（生命周期、状态管理、渲染）
   - HarmonyOS 机制检查（API、权限、性能）
   - 代码逻辑正确性验证
4. **格式化评论**：按照规范格式输出审查意见
5. **提交评论**：将评论提交到 GitCode PR

## 配置

### Access Token

从 `references/access_token.txt` 文件中读取 GitCode API 的 access_token。如果没有该文件，需要用户手动提供。

## 审查评论格式

每条评论遵循以下格式：

```
【AI-Review】【级别】【类型】【子类型】
● 问题: {问题}
● 影响: {影响}
● 建议: {建议}
```

**级别分类**：
- 致命
- 严重
- 一般
- 建议

## 审查重点

### React Native 相关

- 生命周期管理
- 状态管理
- 渲染机制
- Native 模块集成

### 通用代码质量

- 算法正确性
- 边界条件处理
- 错误处理
- 性能优化

## 特殊规则

某些在一般场景下不推荐的代码模式，在特定场景下是允许的：

- `bundle-harmony.ts` 文件中允许使用 console 打印日志
- 允许基于 error 的 message 包装成新的 Error 对象

## 注意事项

- ⚠️ 提交评论时，使用的行号必须是修改后文件的行号
- ⚠️ 在 Windows 环境下，使用 JSON 文件方式提交中文评论
- ⚠️ 审查时需要拉取完整代码，不能仅依赖 diff
- ⚠️ 优先关注逻辑正确性、架构设计、性能问题
- ⚠️ 避免泛泛的编码规范类意见

## 相关文档

- [审查指南](references/review-guidelines.md)
- [代码分析模式](references/code-analysis-patterns.md)
- [OHOS/RN 上下文](references/ohos-rn-context.md)
- [GitCode API 文档](https://docs.atomgit.com/docs/apis/)
