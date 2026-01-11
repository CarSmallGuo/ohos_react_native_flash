/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "DirectNodeOpQueue.h"
#include <thread>

namespace rnoh {

void DirectNodeOpQueue::pushCreate(
    Tag tag,
    SurfaceId surfaceId,
    const std::string& componentName,
    ComponentHandle componentHandle,
    Props::Shared props,
    State::Shared state,
    SharedEventEmitter eventEmitter) {
  // 🔥 v3.17 优化：使用 try_lock 避免 JS 线程阻塞
  // 如果主线程正在交换，则短暂自旋等待
  DirectNodeOp op = {
      .type = DirectNodeOpType::CREATE,
      .tag = tag,
      .componentName = componentName,
      .componentHandle = componentHandle,
      .surfaceId = surfaceId,
      .props = std::move(props),
      .state = std::move(state),
      .eventEmitter = std::move(eventEmitter),
  };
  
  // 快速路径：尝试无阻塞获取锁
  while (true) {
    if (m_createWriteMutex.try_lock()) {
      int idx = m_writeBufferIndex.load(std::memory_order_acquire);
      m_createBuffers[idx].push_back(std::move(op));
      m_createWriteMutex.unlock();
      return;
    }
    // 如果锁被占用（主线程正在交换），短暂让出 CPU
    std::this_thread::yield();
  }
}

void DirectNodeOpQueue::pushUpdateProps(Tag tag, Props::Shared props) {
  std::lock_guard<std::mutex> lock(m_mutex);
  m_operations.push_back({
      .type = DirectNodeOpType::UPDATE_PROPS,
      .tag = tag,
      .props = std::move(props),
  });
}

void DirectNodeOpQueue::pushUpdateState(Tag tag, State::Shared state) {
  std::lock_guard<std::mutex> lock(m_mutex);
  m_operations.push_back({
      .type = DirectNodeOpType::UPDATE_STATE,
      .tag = tag,
      .state = std::move(state),
  });
}

void DirectNodeOpQueue::pushAppendChild(Tag parentTag, Tag childTag) {
  std::lock_guard<std::mutex> lock(m_mutex);
  m_operations.push_back({
      .type = DirectNodeOpType::APPEND_CHILD,
      .tag = childTag,
      .parentTag = parentTag,
  });
}

void DirectNodeOpQueue::pushInsertChild(
    Tag parentTag,
    Tag childTag,
    size_t index) {
  std::lock_guard<std::mutex> lock(m_mutex);
  m_operations.push_back({
      .type = DirectNodeOpType::INSERT_CHILD,
      .tag = childTag,
      .parentTag = parentTag,
      .index = index,
  });
}

void DirectNodeOpQueue::pushRemoveChild(Tag parentTag, Tag childTag) {
  std::lock_guard<std::mutex> lock(m_mutex);
  m_operations.push_back({
      .type = DirectNodeOpType::REMOVE_CHILD,
      .tag = childTag,
      .parentTag = parentTag,
  });
}

void DirectNodeOpQueue::pushDelete(Tag tag) {
  std::lock_guard<std::mutex> lock(m_mutex);
  m_operations.push_back({
      .type = DirectNodeOpType::DELETE,
      .tag = tag,
  });
}

std::vector<DirectNodeOp> DirectNodeOpQueue::flush() {
  std::vector<DirectNodeOp> ops;
  
  // 🔥 v3.16 优化：交换缓冲区并获取所有 CREATE 操作
  {
    std::lock_guard<std::mutex> swapLock(m_createSwapMutex);
    std::lock_guard<std::mutex> writeLock(m_createWriteMutex);
    
    // 交换缓冲区索引
    int oldIdx = m_writeBufferIndex.load(std::memory_order_acquire);
    int newIdx = 1 - oldIdx;
    m_writeBufferIndex.store(newIdx, std::memory_order_release);
    
    // 获取旧缓冲区的数据
    ops = std::move(m_createBuffers[oldIdx]);
    m_createBuffers[oldIdx].clear();
  }
  
  // 清空当前读取缓冲
  m_currentReadBuffer.clear();
  m_currentReadIndex = 0;
  
  {
    std::lock_guard<std::mutex> lock(m_mutex);
    // 将其他操作追加到结果中
    ops.insert(ops.end(), 
               std::make_move_iterator(m_operations.begin()),
               std::make_move_iterator(m_operations.end()));
    m_operations.clear();
  }
  
  return ops;
}

bool DirectNodeOpQueue::hasOperations() const {
  // 检查 CREATE 缓冲区
  if (m_currentReadIndex < m_currentReadBuffer.size()) {
    return true;
  }
  
  {
    std::lock_guard<std::mutex> lock(m_createWriteMutex);
    int idx = m_writeBufferIndex.load(std::memory_order_acquire);
    if (!m_createBuffers[idx].empty()) return true;
  }
  
  {
    std::lock_guard<std::mutex> lock(m_mutex);
    return !m_operations.empty();
  }
}

void DirectNodeOpQueue::clear() {
  {
    std::lock_guard<std::mutex> swapLock(m_createSwapMutex);
    std::lock_guard<std::mutex> writeLock(m_createWriteMutex);
    m_createBuffers[0].clear();
    m_createBuffers[1].clear();
    m_currentReadBuffer.clear();
    m_currentReadIndex = 0;
  }
  {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_operations.clear();
  }
}

size_t DirectNodeOpQueue::size() const {
  size_t total = 0;
  
  // 当前读缓冲剩余
  total += (m_currentReadBuffer.size() - m_currentReadIndex);
  
  {
    std::lock_guard<std::mutex> lock(m_createWriteMutex);
    int idx = m_writeBufferIndex.load(std::memory_order_acquire);
    total += m_createBuffers[idx].size();
  }
  {
    std::lock_guard<std::mutex> lock(m_mutex);
    total += m_operations.size();
  }
  return total;
}

bool DirectNodeOpQueue::hasCreateOperations() const {
  // 🔥 v3.16 优化：检查当前读缓冲和写缓冲
  // 先检查当前读缓冲（无锁）
  if (m_currentReadIndex < m_currentReadBuffer.size()) {
    return true;
  }
  
  // 再检查写缓冲
  std::lock_guard<std::mutex> lock(m_createWriteMutex);
  int idx = m_writeBufferIndex.load(std::memory_order_acquire);
  return !m_createBuffers[idx].empty();
}

std::optional<DirectNodeOp> DirectNodeOpQueue::popFrontCreate() {
  // 🔥 v3.17 优化：从当前读缓冲取出（无锁）
  if (m_currentReadIndex < m_currentReadBuffer.size()) {
    return std::move(m_currentReadBuffer[m_currentReadIndex++]);
  }
  
  // 读缓冲已空，尝试交换
  m_currentReadBuffer.clear();
  m_currentReadIndex = 0;
  
  // 快速检查
  bool hasData = false;
  {
    std::lock_guard<std::mutex> writeLock(m_createWriteMutex);
    int idx = m_writeBufferIndex.load(std::memory_order_acquire);
    hasData = !m_createBuffers[idx].empty();
  }
  
  if (!hasData) {
    return std::nullopt;
  }
  
  // 执行交换
  {
    std::lock_guard<std::mutex> swapLock(m_createSwapMutex);
    std::lock_guard<std::mutex> writeLock(m_createWriteMutex);
    
    int oldIdx = m_writeBufferIndex.load(std::memory_order_acquire);
    if (m_createBuffers[oldIdx].empty()) {
      return std::nullopt;
    }
    
    int newIdx = 1 - oldIdx;
    m_writeBufferIndex.store(newIdx, std::memory_order_release);
    
    m_currentReadBuffer.swap(m_createBuffers[oldIdx]);
    m_currentReadIndex = 0;
  }
  
  if (m_currentReadIndex < m_currentReadBuffer.size()) {
    return std::move(m_currentReadBuffer[m_currentReadIndex++]);
  }
  
  return std::nullopt;
}

std::vector<DirectNodeOp> DirectNodeOpQueue::popFrontCreateBatch(size_t maxCount) {
  // 🔥 v3.17 优化：减少交换频率，只在读缓冲完全耗尽时才交换
  std::vector<DirectNodeOp> result;
  result.reserve(maxCount);
  
  // 先从当前读缓冲取（无锁）
  while (result.size() < maxCount && m_currentReadIndex < m_currentReadBuffer.size()) {
    result.push_back(std::move(m_currentReadBuffer[m_currentReadIndex++]));
  }
  
  // 如果读缓冲已完全耗尽，才考虑交换
  if (m_currentReadIndex >= m_currentReadBuffer.size() && result.size() < maxCount) {
    // 先清空读缓冲，释放内存
    m_currentReadBuffer.clear();
    m_currentReadIndex = 0;
    
    // 快速检查是否有数据可交换（短暂持锁）
    bool hasData = false;
    {
      std::lock_guard<std::mutex> writeLock(m_createWriteMutex);
      int idx = m_writeBufferIndex.load(std::memory_order_acquire);
      hasData = !m_createBuffers[idx].empty();
    }
    
    if (hasData) {
      // 执行交换
      std::lock_guard<std::mutex> swapLock(m_createSwapMutex);
      std::lock_guard<std::mutex> writeLock(m_createWriteMutex);
      
      int oldIdx = m_writeBufferIndex.load(std::memory_order_acquire);
      if (!m_createBuffers[oldIdx].empty()) {
        int newIdx = 1 - oldIdx;
        m_writeBufferIndex.store(newIdx, std::memory_order_release);
        
        // 使用 swap 替代 move，更快
        m_currentReadBuffer.swap(m_createBuffers[oldIdx]);
        m_currentReadIndex = 0;
      }
    }
    
    // 继续从新的读缓冲取
    while (result.size() < maxCount && m_currentReadIndex < m_currentReadBuffer.size()) {
      result.push_back(std::move(m_currentReadBuffer[m_currentReadIndex++]));
    }
  }
  
  return result;
}

void DirectNodeOpQueue::pushBackCreateBatch(const std::vector<DirectNodeOp>& operations) {
  if (operations.empty()) {
    return;
  }
  
  // 🔥 v3.16 优化：插入到当前读缓冲的当前位置
  // 先将未读取的部分和新操作合并
  std::vector<DirectNodeOp> newBuffer;
  newBuffer.reserve(operations.size() + (m_currentReadBuffer.size() - m_currentReadIndex));
  
  // 添加要放回的操作
  newBuffer.insert(newBuffer.end(), operations.begin(), operations.end());
  
  // 添加剩余未读取的操作
  for (size_t i = m_currentReadIndex; i < m_currentReadBuffer.size(); ++i) {
    newBuffer.push_back(std::move(m_currentReadBuffer[i]));
  }
  
  m_currentReadBuffer = std::move(newBuffer);
  m_currentReadIndex = 0;
}

} // namespace rnoh

