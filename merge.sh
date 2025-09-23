#!/bin/bash
#!/bin/bash

# ====================== 配置参数 ======================
TARGET_BRANCH="dev"       # 目标分支（当前要合并到的分支）
SOURCE_BRANCH="master"    # 源分支（要合并进来的分支）
BACKUP_DIR="./merge_backup_$(date +%Y%m%d%H%M%S)"  # 备份目录（自动生成时间戳）

# ====================== 函数定义 ======================
log() {
  echo "[$(date +'%Y-%m-%d %H:%M:%S')] $1"
}

error_exit() {
  log "错误：$1"
  exit 1
}

backup_workspace() {
  log "正在备份当前工作目录到 $BACKUP_DIR ..."
  mkdir -p "$BACKUP_DIR" || error_exit "无法创建备份目录 $BACKUP_DIR"
  cp -r . "$BACKUP_DIR" || error_exit "备份失败！"
  log "备份完成。"
}

# ====================== 主流程 ======================
# 1. 检查 Git 是否安装
command -v git >/dev/null 2>&1 || error_exit "Git 未安装，请先安装 Git。"

# 2. 检查当前是否在目标分支（TARGET_BRANCH）
current_branch=$(git rev-parse --abbrev-ref HEAD)
if [ "$current_branch" != "$TARGET_BRANCH" ]; then
  log "当前分支是 $current_branch，需要切换到 $TARGET_BRANCH..."
  git checkout "$TARGET_BRANCH" || error_exit "切换到 $TARGET_BRANCH 失败！"
fi

# 3. 备份当前工作目录（关键！防止误操作）
#backup_workspace

# 4. 尝试合并 SOURCE_BRANCH（允许不相关历史）
log "开始合并 $SOURCE_BRANCH 到 $TARGET_BRANCH（允许不相关历史）..."
if ! git merge --allow-unrelated-histories "$SOURCE_BRANCH"; then
  log "合并过程中出现冲突（或错误），开始处理冲突..."

  # 5. 定位所有冲突文件（状态为 Unmerged）
  conflict_files=$(git diff --name-only --diff-filter=U)
  if [ -z "$conflict_files" ]; then
    error_exit "未检测到冲突文件，但合并失败！请手动检查。"
  fi
  log "检测到冲突文件数量：$(echo "$conflict_files" | wc -l)"

  # 6. 批量用 SOURCE_BRANCH（master）的版本覆盖冲突文件
  log "正在用 $SOURCE_BRANCH 的版本覆盖冲突文件..."
  echo "$conflict_files" | xargs -I {} git checkout --theirs "{}" || error_exit "覆盖冲突文件失败！"

  # 7. 标记所有冲突文件为已解决
  git add . || error_exit "git add 失败！"

  # 8. 提交合并结果
  log "提交合并结果..."
  git commit -s -m "Merge $SOURCE_BRANCH into $TARGET_BRANCH (auto-resolve $(( $(echo "$conflict_files" | wc -l) )) conflicts with $SOURCE_BRANCH version)" || error_exit "提交失败！"
else
  log "合并成功，无冲突！"
fi

log "操作完成！"
