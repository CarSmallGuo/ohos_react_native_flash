/**
 * Created on 2025/9/22
 */
package reactnative_ohcj.Bridging

type JsiValue = CPointer<Unit>
type JsiRuntime = CPointer<Unit>

// JSI值类型常量
public class JsiValueKind {
    public static let UndefinedKind = 0
    public static let NullKind = 1
    public static let BooleanKind = 2
    public static let NumberKind = 3
    public static let SymbolKind = 4
    public static let BigIntKind = 5
    public static let StringKind = 6
    public static let ObjectKind = 7
    public static let PointerKind = 4 // 与SYMBOL_KIND相同的值
}


foreign {
    // 创建值函数
    func jsiValue_createUndefined(rt: JsiRuntime): JsiValue
    func jsiValue_createNull(rt: JsiRuntime): JsiValue
    func jsiValue_createBoolean(rt: JsiRuntime, value: Bool): JsiValue
    func jsiValue_createNumber(rt: JsiRuntime, value: Float64): JsiValue
    func jsiValue_createString(rt: JsiRuntime, str: CString): JsiValue
    func jsiValue_createObject(rt: JsiRuntime): JsiValue
    func jsiValue_createArray(rt: JsiRuntime, length: Int64): JsiValue
    
    // 类型检查函数
    func jsiValue_getType(value: JsiValue): Int32
    func jsiValue_isUndefined(value: JsiValue): Bool
    func jsiValue_isNull(value: JsiValue): Bool
    func jsiValue_isBoolean(value: JsiValue): Bool
    func jsiValue_isNumber(value: JsiValue): Bool
    func jsiValue_isString(value: JsiValue): Bool
    func jsiValue_isObject(value: JsiValue): Bool
    func jsiValue_isArray(value: JsiValue): Bool
    func jsiValue_isFunction(value: JsiValue): Bool
    
    // 获取值函数
    func jsiValue_getBoolean(value: JsiValue): Bool
    func jsiValue_getNumber(value: JsiValue): Float64
    func jsiValue_getString(value: JsiValue): CString
    
    // 对象操作函数
    func jsiValue_setProperty(object: JsiValue, name: CString, value: JsiValue): Unit
    func jsiValue_getProperty(object: JsiValue, name: CString): JsiValue
    func jsiValue_hasProperty(object: JsiValue, name: CString): Bool
    func jsiValue_deleteProperty(object: JsiValue, name: CString): Bool
    
    // 数组操作函数
    func jsiValue_setArrayElement(array: JsiValue, index: Int64, value: JsiValue): Unit
    func jsiValue_getArrayElement(array: JsiValue, index: Int64): JsiValue
    func jsiValue_getArrayLength(array: JsiValue): Int64
    
    // 函数操作函数
    //func jsiValue_createFunction(rt: JsiRuntime, name: CString, funcPtr: CFunc<(Int32, JsiValue*, JsiValue*) -> Unit>): JsiValue
    
    // 值释放函数
    //func jsiValue_deleteValue(value: JsiValue): Unit
}