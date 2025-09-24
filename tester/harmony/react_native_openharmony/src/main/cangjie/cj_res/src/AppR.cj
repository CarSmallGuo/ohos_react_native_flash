package cj_res_react_native_openharmony

import std.collection.*

public class AppString {
	public var page_show = 67108864
}

public class AppFloat {
	public var page_text_font_size = 67108865
}

public class app {
	public static let string = AppString()
	public static let float = AppFloat()
}

public func updatereact_native_openharmonyRes(resourceMap: HashMap<String, Int64>) {
	app.string.page_show = resourceMap["string page_show"]
	app.float.page_text_font_size = resourceMap["float page_text_font_size"]
}

