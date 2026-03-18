---
name: review-ohos-react-native-pr
description: 审查/检视 GitCode 平台上的 ohos_react_native 仓库 Pull Request 代码变更，输出高质量的代码审查评论并提交到 PR。需要结合代码上下文（包括整个文件甚至跨文件的函数调用关系）进行逻辑检视，避免泛泛的编码规范类意见。ohos_react_native 仓库用于 RN 框架（React Native）适配 OpenHarmony 系统，需要同时考虑 RN 框架机制和 OpenHarmony 系统机制。如果是检视其他代码仓的PR，也需要考虑对应的框架机制和系统机制。
---

## 快速开始

审查 PR 的基本流程：

1. 获取 PR 信息（文件变更、详情）
2. 获取完整文件内容用于上下文分析
3. 执行代码审查分析（结合跨文件调用关系）
4. 格式化审查评论
5. 提交评论到 GitCode

## 使用方式

当用户请求审查 ohos_react_native 仓库的 PR 时使用此 skill。

### 获取access_token

从 [access_token文件](references/access_token.txt)中读取access_token，若没有该文件，则需用户手动提供access_token。

### 获取 PR 信息

```bash
# 获取 PR 文件变更
GET https://gitcode.com/api/v5/repos/{repo_owner}/{repo_name}/pulls/{pr_number}/files.json?access_token={access_token}

# 获取 PR 详情
GET https://gitcode.com/api/v5/repos/{repo_owner}/{repo_name}/pulls/{pr_number}?access_token={access_token}
```

### 获取完整文件内容

对于每个变更的文件，获取修改后的完整文件内容。这对于理解代码上下文至关重要。

```bash
# 获取文件完整内容
GET https://raw.gitcode.com/{repo_owner}/{repo_name}/{commit_sha}/{file_path}
```

### 代码审查分析

执行深度代码审查，包括：

- **代码上下文分析**：理解修改代码所在的函数、类、模块
- **跨文件调用关系**：分析函数调用链、依赖关系
- **RN 框架机制**：考虑 React Native 的生命周期、状态管理、渲染机制
- **OpenHarmony 机制**：考虑鸿蒙系统的 API、权限、性能特性
- **代码逻辑正确性**：验证算法、边界条件、错误处理

详见 [审查指南](references/review-guidelines.md)

### 格式化审查评论

每条评论格式：

```
【AI-Review】【级别】【类型】【子类型】
● 问题: {问题}
● 影响: {影响}
● 建议: {建议}
```

级别：致命、严重、一般、建议

详见 [评论格式规范](references/review-guidelines.md#评论格式)

### 提交评论到 GitCode

使用 JSON 文件方式提交，避免 Windows 编码问题：

```bash
# 创建评论 JSON 文件
cat > /tmp/comment.json << 'EOF'
{
  "path": "path/to/file.cpp",
  "position": 146,
  "body": "【AI-Review】【严重】【基础代码问题】【多线程问题】问题描述...",
  "line_type": "new"
}
EOF

# 提交评论
curl -X POST "https://api.atomgit.com/api/v5/repos/{owner}/{repo}/pulls/{number}/comments" \
  -H "Authorization: Bearer {token}" \
  -H "Content-Type: application/json" \
  -d @/tmp/comment.json
```

## 高级功能

### 代码模式识别

识别常见的代码模式和反模式，详见 [代码分析模式](references/code-analysis-patterns.md)

### 上下文分析策略

- **函数级分析**：理解函数的输入、输出、副作用
- **类级分析**：理解类的职责、继承关系、状态管理
- **模块级分析**：理解模块的接口、依赖、导出
- **跨模块分析**：理解模块间的交互、数据流

## 允许的代码模式

某些在一般场景下不推荐的代码模式，在特定场景下是允许的：

- `bundle-harmony.ts` 文件中允许使用 console 打印日志
- 允许基于 error 的 message 包装成新的 Error 对象

## API 参考

| API | 描述 |
|-----|------|
| [GitCode API 文档](https://docs.atomgit.com/docs/apis/) | 完整的 GitCode API 文档 |
| `GET /api/v5/repos/:owner/:repo/pulls/:number/files.json` | 获取 PR 文件变更 |
| `GET /api/v5/repos/:owner/:repo/pulls/:number` | 获取 PR 详情 |
| `POST /api/v5/repos/:owner/:repo/pulls/:number/comments` | 提交 PR 评论 |

## 注意事项

- 提交评论时，使用的行号必须是修改后文件的行号
- 在 Windows 环境下，使用 JSON 文件方式提交中文评论
- 审查时需要拉取完整代码，不能仅依赖 diff
- 优先关注逻辑正确性、架构设计、性能问题
- 避免泛泛的编码规范类意见
