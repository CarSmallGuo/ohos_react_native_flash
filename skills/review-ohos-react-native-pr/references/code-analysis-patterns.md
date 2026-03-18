# 代码分析模式

## 常见代码模式

### 1. 单例模式

**识别特征**：
- 私有静态实例
- 私有构造函数
- 公共静态访问方法

**示例**：
```cpp
class MySingleton {
private:
    static MySingleton* instance;
    MySingleton() {}

public:
    static MySingleton* getInstance() {
        if (!instance) {
            instance = new MySingleton();
        }
        return instance;
    }
};
```

**审查要点**：
- [ ] 线程安全性（是否需要加锁）
- [ ] 内存泄漏（是否正确释放）
- [ ] 拷贝构造和赋值是否禁用

### 2. 工厂模式

**识别特征**：
- 创建对象的静态方法
- 根据参数返回不同类型的对象
- 使用基类指针返回

**示例**：
```cpp
class ShapeFactory {
public:
    static Shape* createShape(ShapeType type) {
        switch (type) {
            case CIRCLE: return new Circle();
            case RECTANGLE: return new Rectangle();
        }
    }
};
```

**审查要点**：
- [ ] 内存管理（谁负责释放）
- [ ] 是否支持所有类型
- [ ] 错误处理（未知类型）

### 3. 观察者模式

**识别特征**：
- 主题（Subject）维护观察者列表
- 观察者注册/注销方法
- 通知方法遍历观察者

**示例**：
```cpp
class Subject {
private:
    std::vector<Observer*> observers;

public:
    void addObserver(Observer* obs) {
        observers.push_back(obs);
    }

    void notify() {
        for (auto obs : observers) {
            obs->update();
        }
    }
};
```

**审查要点**：
- [ ] 线程安全性
- [ ] 观察者注销时的正确性
- [ ] 通知时的异常处理

### 4. RAII (资源获取即初始化)

**识别特征**：
- 构造函数获取资源
- 析构函数释放资源
- 禁用拷贝构造和赋值

**示例**：
```cpp
class FileHandle {
private:
    FILE* file;

public:
    FileHandle(const char* path) {
        file = fopen(path, "r");
    }

    ~FileHandle() {
        if (file) fclose(file);
    }

    // 禁用拷贝
    FileHandle(const FileHandle&) = delete;
    FileHandle& operator=(const FileHandle&) = delete;
};
```

**审查要点**：
- [ ] 资源获取失败的处理
- [ ] 异常安全性
- [ ] 移动语义支持

## 常见反模式

### 1. Magic Numbers (魔法数字)

**识别特征**：
- 代码中直接出现的数字常量
- 没有命名或注释说明

**示例**：
```cpp
// 反模式
if (value > 100) {
    // ...
}

// 正确模式
const int MAX_VALUE = 100;
if (value > MAX_VALUE) {
    // ...
}
```

**审查要点**：
- [ ] 数字是否有明确含义
- [ ] 是否应该定义为常量
- [ ] 是否有注释说明

### 2. God Object (上帝对象)

**识别特征**：
- 单个类承担过多职责
- 方法数量过多（> 20）
- 依赖过多其他类

**示例**：
```cpp
class GodObject {
public:
    void doDatabaseOperation();
    void doNetworkRequest();
    void doUIUpdate();
    void doFileIO();
    void doCalculation();
    // ... 更多方法
};
```

**审查要点**：
- [ ] 类的职责是否单一
- [ ] 是否可以拆分成多个类
- [ ] 是否违反单一职责原则

### 3. Feature Envy (特性嫉妒)

**识别特征**：
- 类频繁访问另一个类的内部数据
- 通过 getter/setter 访问大量数据
- 应该在另一个类中实现的方法

**示例**：
```cpp
class A {
private:
    B* b;

public:
    void doWork() {
        // 访问 B 的多个内部方法
        b->getData1();
        b->getData2();
        b->getData3();
    }
};
```

**审查要点**：
- [ ] 方法是否应该在另一个类中
- [ ] 是否违反封装原则
- [ ] 是否需要重构

### 4. Shotgun Surgery (霰弹式修改)

**识别特征**：
- 一个简单修改需要修改多个文件
- 相似的代码分散在多个地方
- 缺乏抽象或公共方法

**示例**：
```cpp
// File1.cpp
void process1() {
    // 相同的验证逻辑
    if (value < 0 || value > 100) return;
}

// File2.cpp
void process2() {
    // 相同的验证逻辑
    if (value < 0 || value > 100) return;
}

// File3.cpp
void process3() {
    // 相同的验证逻辑
    if (value < 0 || value > 100) return;
}
```

**审查要点**：
- [ ] 是否存在重复代码
- [ ] 是否可以提取公共方法
- [ ] 是否需要抽象

### 5. Dead Code (死代码)

**识别特征**：
- 从未被调用的函数
- 永远为 false 的条件分支
- 注释掉的代码块

**示例**：
```cpp
void unusedFunction() {
    // 从未被调用
}

void process() {
    if (false) {
        // 永远不会执行
    }
}
```

**审查要点**：
- [ ] 代码是否真的无用
- [ ] 是否应该删除
- [ ] 是否是预留的扩展点

## 特定领域的模式

### React Native ShadowNode 模式

#### 1. Content 缓存模式

**识别特征**：
- 使用 `std::optional<Content>` 缓存内容
- 检查缓存是否存在
- 缓存失效时重新计算

**示例**：
```cpp
class ParagraphShadowNode {
private:
    mutable std::optional<Content> content_{};

public:
    Content const& getContent() const {
        if (content_.has_value()) {
            return content_.value();
        }
        content_ = calculateContent();
        return content_.value();
    }
};
```

**审查要点**：
- [ ] 缓存失效条件是否正确
- [ ] 是否线程安全
- [ ] 内存使用是否合理

#### 2. State 更新模式

**识别特征**：
- 比较新旧 State
- 只在变化时更新
- 调用 `setStateData()`

**示例**：
```cpp
void updateStateIfNeeded(Content const &content) {
    auto &state = getStateData();

    if (state.attributedString == content.attributedString) {
        return; // 没有变化，不需要更新
    }

    setStateData(ParagraphState{
        content.attributedString,
        content.paragraphAttributes,
        state.paragraphLayoutManager
    });
}
```

**审查要点**：
- [ ] 比较逻辑是否正确
- [ ] 是否触发必要的重新渲染
- [ ] 状态更新是否原子

### HarmonyOS NAPI 模式

#### 1. 引用管理模式

**识别特征**：
- 使用 `napi_ref` 存储跨环境的引用
- 创建和删除引用配对
- 使用 `napi_get_reference_value` 获取值

**示例**：
```cpp
napi_ref createRef(napi_env env, napi_value value) {
    napi_ref ref;
    napi_create_reference(env, value, 1, &ref);
    return ref;
}

void deleteRef(napi_env env, napi_ref ref) {
    napi_delete_reference(env, ref);
}
```

**审查要点**：
- [ ] 引用是否正确删除
- [ ] 是否存在内存泄漏
- [ ] 引用计数是否正确

#### 2. 线程安全函数模式

**识别特征**：
- 使用 `napi_threadsafe_function`
- 创建线程安全函数
- 从工作线程调用 JS

**示例**：
```cpp
napi_threadsafe_function tsfn;

void callFromWorkerThread() {
    napi_threadsafe_function_call_js(
        tsfn,
        nullptr,
        callback,
        nullptr
    );
}
```

**审查要点**：
- [ ] 线程安全函数是否正确释放
- [ ] 错误处理是否完善
- [ ] 是否存在竞态条件

## 性能模式

### 1. 延迟初始化

**识别特征**：
- 使用 `std::optional` 或指针
- 首次访问时初始化
- 后续访问直接使用

**示例**：
```cpp
class LazyObject {
private:
    mutable std::optional<ExpensiveType> cached_;

public:
    ExpensiveType const& get() const {
        if (!cached_.has_value()) {
            cached_ = computeExpensiveValue();
        }
        return cached_.value();
    }
};
```

**审查要点**：
- [ ] 初始化是否线程安全
- [ ] 是否存在重复初始化
- [ ] 内存使用是否合理

### 2. 对象池模式

**识别特征**：
- 预分配对象池
- 从池中获取对象
- 使用后归还到池

**示例**：
```cpp
class ObjectPool {
private:
    std::vector<Object*> pool;

public:
    Object* acquire() {
        if (pool.empty()) {
            return new Object();
        }
        auto obj = pool.back();
        pool.pop_back();
        return obj;
    }

    void release(Object* obj) {
        obj->reset();
        pool.push_back(obj);
    }
};
```

**审查要点**：
- [ ] 对象是否正确重置
- [ ] 池大小是否合理
- [ ] 是否存在内存泄漏

## 并发模式

### 1. 双重检查锁定

**识别特征**：
- 检查 -> 加锁 -> 再检查
- 用于延迟初始化单例

**示例**：
```cpp
class Singleton {
private:
    static Singleton* instance;
    static std::mutex mutex;

public:
    static Singleton* getInstance() {
        if (!instance) {
            std::lock_guard<std::mutex> lock(mutex);
            if (!instance) {
                instance = new Singleton();
            }
        }
        return instance;
    }
};
```

**审查要点**：
- [ ] 是否线程安全
- [ ] 是否存在内存序问题
- [ ] 是否可以使用更简单的方式

### 2. 读写锁模式

**识别特征**：
- 使用 `std::shared_mutex`
- 读操作使用共享锁
- 写操作使用独占锁

**示例**：
```cpp
class ThreadSafeCache {
private:
    std::shared_mutex mutex;
    std::map<Key, Value> cache;

public:
    Value get(Key key) {
        std::shared_lock<std::shared_mutex> lock(mutex);
        return cache[key];
    }

    void set(Key key, Value value) {
        std::unique_lock<std::shared_mutex> lock(mutex);
        cache[key] = value;
    }
};
```

**审查要点**：
- [ ] 锁的粒度是否合适
- [ ] 是否存在死锁
- [ ] 性能是否可接受

## 审查检查清单

### 通用检查

- [ ] 代码是否清晰易懂
- [ ] 命名是否恰当
- [ ] 注释是否必要且准确
- [ ] 是否存在重复代码
- [ ] 错误处理是否完善

### C++ 特定检查

- [ ] 内存管理是否正确
- [ ] 是否存在内存泄漏
- [ ] 智能指针使用是否恰当
- [ ] 异常安全性
- [ ] RAII 原则是否遵循

### 并发检查

- [ ] 共享变量是否受保护
- [ ] 锁的使用是否正确
- [ ] 是否存在竞态条件
- [ ] 是否存在死锁
- [ ] 原子操作是否正确

### 性能检查

- [ ] 算法复杂度是否合理
- [ ] 是否存在不必要的拷贝
- [ ] 缓存使用是否恰当
- [ ] 是否存在性能瓶颈

### 安全检查

- [ ] 输入验证是否完善
- [ ] 是否存在缓冲区溢出
- [ ] 敏感信息是否保护
- [ ] 错误信息是否泄露信息
