/**
 * Created on 2025/9/23
 */
package reactnative_ohcj.RNOHCorePackage.turboModules.Blob

import std.collection.HashMap

import reactnative_ohcj.Bridging.*

let tmpRegister = HashMap<Int64, Array<Byte>>()

@C
public func readAsText(blob: BlobMetadata, promise: JsiPromise): Unit {
    //let id = blob.blobId.toString()
    let bytes = String.fromUtf8(tmpRegister.get(1).getOrThrow())
    let result = unsafe  {LibC.mallocCString(bytes)}
    promise.resolve(CPointer<Unit>(result.getChars()), JsiValueKind.StringKind)
}

let _ = unsafe {
    //registerReadAsTextCallback(readAsText)
    tmpRegister.put(1, unsafe {###"一 乙 二 十 丁 厂 七 卜 人 入 八 九 几 儿 了 力 乃 又
三 于 干 亏 士 工 土 才 寸 下 大 与 上 小 口 巾 山
千 乞 川 亿 个 勺 久 凡 及 夕 丸 么 广 亡 门 义 之 尸
己 已 子 卫 也 女 飞 刃 习 叉 马 乡 丰 王 井 开 夫 天
无 元 专 云 扎 艺 木 五 支 厅 不 太 犬 区 历 尤 友 匹
车 巨 牛 羊 网 羽 办 事 年 白 上 皮 化 百 耕 分 特 电
京 斯 世 气
"###.rawData()})
}
