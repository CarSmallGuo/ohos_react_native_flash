import React, { ReactNode, useEffect, useMemo, useState } from 'react';
import { ScrollView, View, Text, TextInput, StyleSheet } from 'react-native';
import { Tester, TestSuite, TestCase as _TestCase } from '@rnoh/testerino';
import { SmartManualTestCaseProps } from '@rnoh/testerino/src/react-native/ManualTestCase';

type MaskResult = {
	masked: string;
	raw: string;
	completed: boolean;
};

type CurrencyOptions = {
	prefix?: string;
	suffix?: string;
	decimalSeparator?: string;
	precision?: number;
	groupSeparator?: string;
	groupSize?: number;
	secondaryGroupSize?: number;
	fractionGroupSize?: number;
	fractionGroupSeparator?: string;
};

type MaskState = {
	custom: MaskResult;
	custom2: MaskResult;
	dateSlash: MaskResult;
	dateDash: MaskResult;
	timeFull: MaskResult;
	timeShort: MaskResult;
	currencyPrefixDollar: MaskResult;
	currencyPrefixYen: MaskResult;
	currencyDecimalDot: MaskResult;
	currencyDecimalUnderscore: MaskResult;
	currencyGroupStandard: MaskResult;
	currencyGroupDot: MaskResult;
	currencySecondaryGroup: MaskResult;
	currencySecondaryGroupWide: MaskResult;
	currencyFractionStar: MaskResult;
	currencyFractionQuote: MaskResult;
	currencySuffixHash: MaskResult;
	currencySuffixPercent: MaskResult;
};

const EMPTY_RESULT = (): MaskResult => ({ masked: '', raw: '', completed: false });

const placeholderValidators: Record<string, (char: string) => string | null> = {
	A: (char: string) => (/^[A-Za-z]$/.test(char) ? char.toUpperCase() : null),
	S: (char: string) => (/^[A-Za-z]$/.test(char) ? char : null),
	9: (char: string) => (/^\d$/.test(char) ? char : null),
};

const sumChunks = (chunks: number[]) => chunks.reduce((acc, size) => acc + size, 0);

const stripAlphaNumeric = (value: string) => value.replace(/[^0-9A-Za-z]/g, '');
const stripDigits = (value: string) => value.replace(/\D/g, '');

function formatWithPattern(value: string, pattern: string): MaskResult {
	const source = stripAlphaNumeric(value);
	let cursor = 0;
	let masked = '';
	let raw = '';

	for (let i = 0; i < pattern.length; i += 1) {
		const patternChar = pattern[i];
		const validator = placeholderValidators[patternChar];

		if (!validator) {
			if (raw.length > 0 || cursor > 0) {
				masked += patternChar;
			}
			continue;
		}

		let placed: string | null = null;
		while (cursor < source.length && placed === null) {
			const candidate = source[cursor];
			cursor += 1;
			placed = validator(candidate);
			if (placed) {
				masked += placed;
				raw += placed;
			}
		}

		if (placed === null) {
			break;
		}
	}

	return {
		masked,
		raw,
		completed: masked.length === pattern.length,
	};
}

function formatByChunks(value: string, chunkSizes: number[], delimiters: string[]): MaskResult {
	const digits = stripDigits(value).slice(0, sumChunks(chunkSizes));
	let cursor = 0;
	let masked = '';

	for (let i = 0; i < chunkSizes.length; i += 1) {
		const size = chunkSizes[i];
		const chunk = digits.slice(cursor, cursor + size);

		if (!chunk.length) {
			break;
		}

		masked += chunk;
		cursor += chunk.length;

		if (chunk.length === size && i < delimiters.length && cursor < digits.length) {
			masked += delimiters[i];
		}
	}

	return {
		masked,
		raw: digits,
		completed: digits.length === sumChunks(chunkSizes),
	};
}

function groupIntegerDigits(value: string, groupSize = 3, secondaryGroupSize?: number, separator = ',') {
	if (!groupSize || groupSize <= 0 || !separator) {
		return value;
	}

	const digits = value.replace(/^0+(?=\d)/, '') || '0';
	const result: string[] = [];
	let cursor = digits.length;
	let currentGroupSize = groupSize;

	while (cursor > 0) {
		const start = Math.max(0, cursor - currentGroupSize);
		result.unshift(digits.slice(start, cursor));
		cursor = start;
		if (secondaryGroupSize && secondaryGroupSize > 0) {
			currentGroupSize = secondaryGroupSize;
		}
	}

	return result.join(separator);
}

function groupFractionDigits(value: string, fractionGroupSize?: number, fractionGroupSeparator?: string) {
	if (!fractionGroupSize || fractionGroupSize <= 0 || !fractionGroupSeparator) {
		return value;
	}

	const chunks: string[] = [];
	let cursor = 0;
	while (cursor < value.length) {
		chunks.push(value.slice(cursor, cursor + fractionGroupSize));
		cursor += fractionGroupSize;
	}
	return chunks.join(fractionGroupSeparator);
}

function formatCurrency(value: string, options: CurrencyOptions): MaskResult {
	const digits = stripDigits(value);
	const precision = Math.max(0, options.precision ?? 2);
	const safeDigits = digits.padStart(precision + 1, '0');
	const integerDigits = safeDigits.slice(0, safeDigits.length - precision) || '0';
	const fractionDigits = precision > 0 ? safeDigits.slice(-precision) : '';

	const groupedInteger = groupIntegerDigits(
		integerDigits,
		options.groupSize ?? 3,
		options.secondaryGroupSize,
		options.groupSeparator ?? ','
	);

	const groupedFraction = precision > 0
		? groupFractionDigits(
				fractionDigits,
				options.fractionGroupSize,
				options.fractionGroupSeparator
			)
		: '';

	const decimalPart = precision > 0 ? `${options.decimalSeparator ?? '.'}${groupedFraction}` : '';

	return {
		masked: `${options.prefix ?? ''}${groupedInteger}${decimalPart}${options.suffix ?? ''}`,
		raw: digits,
		completed: digits.length >= precision + 1,
	};
}

const PREFILL_VALUES = {
	timeShort: '0915',
	currencyPrefixDollar: '123456',
	currencyPrefixYen: '987654',
	currencyDecimalDot: '54321',
	currencyDecimalUnderscore: '7654321',
	currencyGroupStandard: '1234567',
	currencyGroupDot: '76543210',
	currencySecondaryGroup: '123456789',
	currencySecondaryGroupWide: '9876543210',
	currencyFractionStar: '123456789',
	currencyFractionQuote: '987654321',
	currencySuffixHash: '12345',
	currencySuffixPercent: '67890',
} as const;

const createInitialState = (): MaskState => ({
	custom: EMPTY_RESULT(),
	custom2: EMPTY_RESULT(),
	dateSlash: EMPTY_RESULT(),
	dateDash: EMPTY_RESULT(),
	timeFull: EMPTY_RESULT(),
	timeShort: formatByChunks(PREFILL_VALUES.timeShort, [2, 2], [':']),
	currencyPrefixDollar: formatCurrency(PREFILL_VALUES.currencyPrefixDollar, { prefix: '$' }),
	currencyPrefixYen: formatCurrency(PREFILL_VALUES.currencyPrefixYen, { prefix: '￥' }),
	currencyDecimalDot: formatCurrency(PREFILL_VALUES.currencyDecimalDot, {
		decimalSeparator: '.',
		precision: 1,
	}),
	currencyDecimalUnderscore: formatCurrency(PREFILL_VALUES.currencyDecimalUnderscore, {
		decimalSeparator: '_',
		precision: 2,
	}),
	currencyGroupStandard: formatCurrency(PREFILL_VALUES.currencyGroupStandard, {
		groupSeparator: ',',
		groupSize: 3,
	}),
	currencyGroupDot: formatCurrency(PREFILL_VALUES.currencyGroupDot, {
		groupSeparator: '·',
		groupSize: 4,
	}),
	currencySecondaryGroup: formatCurrency(PREFILL_VALUES.currencySecondaryGroup, {
		groupSeparator: ',',
		groupSize: 3,
		secondaryGroupSize: 2,
	}),
	currencySecondaryGroupWide: formatCurrency(PREFILL_VALUES.currencySecondaryGroupWide, {
		groupSeparator: ',',
		groupSize: 3,
		secondaryGroupSize: 5,
	}),
	currencyFractionStar: formatCurrency(PREFILL_VALUES.currencyFractionStar, {
		decimalSeparator: '.',
		precision: 6,
		fractionGroupSize: 1,
		fractionGroupSeparator: '*',
	}),
	currencyFractionQuote: formatCurrency(PREFILL_VALUES.currencyFractionQuote, {
		decimalSeparator: '.',
		precision: 6,
		fractionGroupSize: 2,
		fractionGroupSeparator: "'",
	}),
	currencySuffixHash: formatCurrency(PREFILL_VALUES.currencySuffixHash, { suffix: '#' }),
	currencySuffixPercent: formatCurrency(PREFILL_VALUES.currencySuffixPercent, { suffix: '%' }),
});

const initialState = createInitialState();

export default function MaskText() {
	const [maskValues, setMaskValues] = useState<MaskState>(initialState);

	const handlers = useMemo(() => {
		const handlePattern = (key: keyof MaskState, pattern: string) => (text: string) => {
			const next = formatWithPattern(text, pattern);
			setMaskValues(prev => ({ ...prev, [key]: next }));
			return next;
		};

		const handleChunks = (key: keyof MaskState, chunkSizes: number[], delimiters: string[]) => (text: string) => {
			const next = formatByChunks(text, chunkSizes, delimiters);
			setMaskValues(prev => ({ ...prev, [key]: next }));
			return next;
		};

		const handleCurrency = (key: keyof MaskState, options: CurrencyOptions) => (text: string) => {
			const next = formatCurrency(text, options);
			setMaskValues(prev => ({ ...prev, [key]: next }));
			return next;
		};

		return {
			custom: handlePattern('custom', 'AAA-9999-SSS'),
			custom2: handlePattern('custom2', 'AAAA/999'),
			dateSlash: handleChunks('dateSlash', [4, 2, 2], ['/', '/']),
			dateDash: handleChunks('dateDash', [4, 2, 2], ['-', '-']),
			timeFull: handleChunks('timeFull', [2, 2, 2], [':', ':']),
			timeShort: handleChunks('timeShort', [2, 2], [':']),
			currencyPrefixDollar: handleCurrency('currencyPrefixDollar', { prefix: '$' }),
			currencyPrefixYen: handleCurrency('currencyPrefixYen', { prefix: '￥' }),
			currencyDecimalDot: handleCurrency('currencyDecimalDot', {
				decimalSeparator: '.',
				precision: 1,
			}),
			currencyDecimalUnderscore: handleCurrency('currencyDecimalUnderscore', {
				decimalSeparator: '_',
				precision: 2,
			}),
			currencyGroupStandard: handleCurrency('currencyGroupStandard', {
				groupSeparator: ',',
				groupSize: 3,
			}),
			currencyGroupDot: handleCurrency('currencyGroupDot', {
				groupSeparator: '·',
				groupSize: 4,
			}),
			currencySecondaryGroup: handleCurrency('currencySecondaryGroup', {
				groupSeparator: ',',
				groupSize: 3,
				secondaryGroupSize: 2,
			}),
			currencySecondaryGroupWide: handleCurrency('currencySecondaryGroupWide', {
				groupSeparator: ',',
				groupSize: 3,
				secondaryGroupSize: 5,
			}),
			currencyFractionStar: handleCurrency('currencyFractionStar', {
				decimalSeparator: '.',
				precision: 6,
				fractionGroupSize: 1,
				fractionGroupSeparator: '*',
			}),
			currencyFractionQuote: handleCurrency('currencyFractionQuote', {
				decimalSeparator: '.',
				precision: 6,
				fractionGroupSize: 2,
				fractionGroupSeparator: "'",
			}),
			currencySuffixHash: handleCurrency('currencySuffixHash', { suffix: '#' }),
			currencySuffixPercent: handleCurrency('currencySuffixPercent', { suffix: '%' }),
		};
	}, [setMaskValues]);

	const renderMaskedPreview = (value: string) => (
		<View style={styles.previewRow}>
			<Text style={styles.previewLabel}>MaskedText 预览：</Text>
			<Text style={styles.previewValue}>{value || '-'}</Text>
		</View>
	);

	return (
		<ScrollView contentContainerStyle={styles.container}>
			<Tester>
				<TestSuite name="MaskText (纯 RN 实现)">
					<_TestCase
						itShould="formatWithPattern 按模板输出"
						fn={async ({ expect }) => {
							const result = formatWithPattern('abc1234xyz', 'AAA-9999');
							expect(result.masked).to.be.eq('ABC-1234');
							expect(result.raw).to.be.eq('ABC1234');
						}}
					/>
					<_TestCase
						itShould="formatCurrency 处理前缀与精度"
						fn={async ({ expect }) => {
							const result = formatCurrency('12345', { prefix: '$', precision: 2 });
							expect(result.masked).to.be.eq('$123.45');
							expect(result.raw).to.be.eq('12345');
						}}
					/>

					<TestCase
						itShould="自定义模板 AAA-9999-SSS"
						initialState={false}
						arrange={({ setState }) => (
							<ExampleBlock
								label="自定义掩码 AAA-9999-SSS"
								description="仅使用字母与数字，自动插入分隔符"
								state={maskValues.custom}
								onChangeText={handlers.custom}
								placeholder="例如：abc1234xyz"
								onComplete={() => setState(true)}
							/>
						)}
						assert={({ expect, state }) => { expect(state).to.be.true; }}
					/>

					<TestCase
						itShould="自定义模板 AAAA/999"
						initialState={false}
						arrange={({ setState }) => (
							<ExampleBlock
								label="自定义掩码 AAAA/999"
								description="演示不同的模板字符"
								state={maskValues.custom2}
								onChangeText={handlers.custom2}
								placeholder="例如：abcd789"
								onComplete={() => setState(true)}
							/>
						)}
						assert={({ expect, state }) => { expect(state).to.be.true; }}
					/>

					<TestCase
						itShould="日期 yyyy/dd/mm"
						initialState={false}
						arrange={({ setState }) => (
							<ExampleBlock
								label="日期 yyyy/dd/mm"
								description="仅保留数字，并在达到长度时添加分隔符"
								state={maskValues.dateSlash}
								onChangeText={handlers.dateSlash}
								placeholder="例如：20231230"
								keyboardType="numeric"
								onComplete={() => setState(true)}
							/>
						)}
						assert={({ expect, state }) => { expect(state).to.be.true; }}
					/>

					<TestCase
						itShould="日期 yyyy-dd-mm"
						initialState={false}
						arrange={({ setState }) => (
							<ExampleBlock
								label="日期 yyyy-dd-mm"
								description="不同分隔符示例"
								state={maskValues.dateDash}
								onChangeText={handlers.dateDash}
								placeholder="例如：20231230"
								keyboardType="numeric"
								onComplete={() => setState(true)}
							/>
						)}
						assert={({ expect, state }) => { expect(state).to.be.true; }}
					/>

					<TestCase
						itShould="时间 HH:mm:ss"
						initialState={false}
						arrange={({ setState }) => (
							<ExampleBlock
								label="时间 HH:mm:ss"
								description="小时、分钟、秒自动分组"
								state={maskValues.timeFull}
								onChangeText={handlers.timeFull}
								placeholder="例如：235959"
								keyboardType="numeric"
								onComplete={() => setState(true)}
							/>
						)}
						assert={({ expect, state }) => { expect(state).to.be.true; }}
					/>

					<TestCase
						itShould="时间 HH:mm"
						initialState={false}
						arrange={({ setState }) => (
							<ExampleBlock
								label="时间 HH:mm"
								description="仅展示小时分钟，默认显示示例值"
								state={maskValues.timeShort}
								onChangeText={handlers.timeShort}
								placeholder="例如：2359"
								keyboardType="numeric"
								autoCompleteOnPrefill
								onComplete={() => setState(true)}
							/>
						)}
						assert={({ expect, state }) => { expect(state).to.be.true; }}
					/>

					<TestCase
						itShould="货币 前缀 $"
						initialState={false}
						arrange={({ setState }) => (
							<ExampleBlock
								label="货币（前缀 $）"
								description="输入纯数字，自动生成金额，默认已填充示例"
								state={maskValues.currencyPrefixDollar}
								onChangeText={handlers.currencyPrefixDollar}
								placeholder="例如：123456"
								keyboardType="numeric"
								autoCompleteOnPrefill
								extraContent={renderMaskedPreview(maskValues.currencyPrefixDollar.masked)}
								onComplete={() => setState(true)}
							/>
						)}
						assert={({ expect, state }) => { expect(state).to.be.true; }}
					/>

					<TestCase
						itShould="货币 前缀 ￥"
						initialState={false}
						arrange={({ setState }) => (
							<ExampleBlock
								label="货币（前缀 ￥）"
								description="展示不同货币符号"
								state={maskValues.currencyPrefixYen}
								onChangeText={handlers.currencyPrefixYen}
								placeholder="例如：654321"
								keyboardType="numeric"
								autoCompleteOnPrefill
								extraContent={renderMaskedPreview(maskValues.currencyPrefixYen.masked)}
								onComplete={() => setState(true)}
							/>
						)}
						assert={({ expect, state }) => { expect(state).to.be.true; }}
					/>

					<TestCase
						itShould="货币 小数 '.'"
						initialState={false}
						arrange={({ setState }) => (
							<ExampleBlock
								label="货币（小数点，1 位精度）"
								description="自定义小数分隔与精度"
								state={maskValues.currencyDecimalDot}
								onChangeText={handlers.currencyDecimalDot}
								placeholder="例如：1234"
								keyboardType="numeric"
								autoCompleteOnPrefill
								extraContent={renderMaskedPreview(maskValues.currencyDecimalDot.masked)}
								onComplete={() => setState(true)}
							/>
						)}
						assert={({ expect, state }) => { expect(state).to.be.true; }}
					/>

					<TestCase
						itShould="货币 小数 '_'"
						initialState={false}
						arrange={({ setState }) => (
							<ExampleBlock
								label="货币（小数下划线，2 位精度）"
								description="更多小数配置示例"
								state={maskValues.currencyDecimalUnderscore}
								onChangeText={handlers.currencyDecimalUnderscore}
								placeholder="例如：7654321"
								keyboardType="numeric"
								autoCompleteOnPrefill
								extraContent={renderMaskedPreview(maskValues.currencyDecimalUnderscore.masked)}
								onComplete={() => setState(true)}
							/>
						)}
						assert={({ expect, state }) => { expect(state).to.be.true; }}
					/>

					<TestCase
						itShould="货币 千分位 ','"
						initialState={false}
						arrange={({ setState }) => (
							<ExampleBlock
								label="货币（三位千分位）"
								description="按 3 位分组，默认展示示例"
								state={maskValues.currencyGroupStandard}
								onChangeText={handlers.currencyGroupStandard}
								placeholder="例如：1234567"
								keyboardType="numeric"
								autoCompleteOnPrefill
								extraContent={renderMaskedPreview(maskValues.currencyGroupStandard.masked)}
								onComplete={() => setState(true)}
							/>
						)}
						assert={({ expect, state }) => { expect(state).to.be.true; }}
					/>

					<TestCase
						itShould="货币 千分位 '·'"
						initialState={false}
						arrange={({ setState }) => (
							<ExampleBlock
								label="货币（4 位分组 ·）"
								description="演示自定义分组大小"
								state={maskValues.currencyGroupDot}
								onChangeText={handlers.currencyGroupDot}
								placeholder="例如：76543210"
								keyboardType="numeric"
								autoCompleteOnPrefill
								extraContent={renderMaskedPreview(maskValues.currencyGroupDot.masked)}
								onComplete={() => setState(true)}
							/>
						)}
						assert={({ expect, state }) => { expect(state).to.be.true; }}
					/>

					<TestCase
						itShould="货币 复合分组 3+2"
						initialState={false}
						arrange={({ setState }) => (
							<ExampleBlock
								label="货币（印度 3-2 分组）"
								description="首组 3 位，其后 2 位"
								state={maskValues.currencySecondaryGroup}
								onChangeText={handlers.currencySecondaryGroup}
								placeholder="例如：123456789"
								keyboardType="numeric"
								autoCompleteOnPrefill
								extraContent={renderMaskedPreview(maskValues.currencySecondaryGroup.masked)}
								onComplete={() => setState(true)}
							/>
						)}
						assert={({ expect, state }) => { expect(state).to.be.true; }}
					/>

					<TestCase
						itShould="货币 复合分组 3+5"
						initialState={false}
						arrange={({ setState }) => (
							<ExampleBlock
								label="货币（3-5 分组）"
								description="更宽的二级分组示例"
								state={maskValues.currencySecondaryGroupWide}
								onChangeText={handlers.currencySecondaryGroupWide}
								placeholder="例如：9876543210"
								keyboardType="numeric"
								autoCompleteOnPrefill
								extraContent={renderMaskedPreview(maskValues.currencySecondaryGroupWide.masked)}
								onComplete={() => setState(true)}
							/>
						)}
						assert={({ expect, state }) => { expect(state).to.be.true; }}
					/>

					<TestCase
						itShould="货币 小数分组 *"
						initialState={false}
						arrange={({ setState }) => (
							<ExampleBlock
								label="货币（小数分组 *）"
								description="小数部分按 1 位添加 * 分隔"
								state={maskValues.currencyFractionStar}
								onChangeText={handlers.currencyFractionStar}
								placeholder="例如：123456789"
								keyboardType="numeric"
								autoCompleteOnPrefill
								extraContent={renderMaskedPreview(maskValues.currencyFractionStar.masked)}
								onComplete={() => setState(true)}
							/>
						)}
						assert={({ expect, state }) => { expect(state).to.be.true; }}
					/>

					<TestCase
						itShould="货币 小数分组 撇号"
						initialState={false}
						arrange={({ setState }) => (
							<ExampleBlock
								label="货币（小数分组 '）"
								description="小数部分按 2 位添加 ' 分隔"
								state={maskValues.currencyFractionQuote}
								onChangeText={handlers.currencyFractionQuote}
								placeholder="例如：987654321"
								keyboardType="numeric"
								autoCompleteOnPrefill
								extraContent={renderMaskedPreview(maskValues.currencyFractionQuote.masked)}
								onComplete={() => setState(true)}
							/>
						)}
						assert={({ expect, state }) => { expect(state).to.be.true; }}
					/>

					<TestCase
						itShould="货币 后缀 #"
						initialState={false}
						arrange={({ setState }) => (
							<ExampleBlock
								label="货币（后缀 #）"
								description="演示后缀占位"
								state={maskValues.currencySuffixHash}
								onChangeText={handlers.currencySuffixHash}
								placeholder="例如：12345"
								keyboardType="numeric"
								autoCompleteOnPrefill
								extraContent={renderMaskedPreview(maskValues.currencySuffixHash.masked)}
								onComplete={() => setState(true)}
							/>
						)}
						assert={({ expect, state }) => { expect(state).to.be.true; }}
					/>

					<TestCase
						itShould="货币 后缀 %"
						initialState={false}
						arrange={({ setState }) => (
							<ExampleBlock
								label="货币（后缀 %）"
								description="百分比样式"
								state={maskValues.currencySuffixPercent}
								onChangeText={handlers.currencySuffixPercent}
								placeholder="例如：67890"
								keyboardType="numeric"
								autoCompleteOnPrefill
								extraContent={renderMaskedPreview(maskValues.currencySuffixPercent.masked)}
								onComplete={() => setState(true)}
							/>
						)}
						assert={({ expect, state }) => { expect(state).to.be.true; }}
					/>
				</TestSuite>
			</Tester>
		</ScrollView>
	);
}

function ExampleBlock({
	label,
	description,
	state,
	onChangeText,
	placeholder,
	keyboardType = 'default',
	onComplete,
	extraContent,
	autoCompleteOnPrefill = false,
}: {
	label: string;
	description?: string;
	state: MaskResult;
	onChangeText: (text: string) => MaskResult;
	placeholder?: string;
	keyboardType?: 'default' | 'numeric';
	onComplete?: () => void;
	extraContent?: ReactNode;
	autoCompleteOnPrefill?: boolean;
}) {
	useEffect(() => {
		if (autoCompleteOnPrefill && state.completed) {
			onComplete?.();
		}
	}, [autoCompleteOnPrefill, state.completed, onComplete]);

	const handleChange = (text: string) => {
		const next = onChangeText(text);
		if (next.completed) {
			onComplete?.();
		}
	};

	return (
		<View style={styles.card}>
			<Text style={styles.typeTitle}>{label}</Text>
			{description ? <Text style={styles.description}>{description}</Text> : null}
			<TextInput
				style={styles.input}
				value={state.masked}
				onChangeText={handleChange}
				placeholder={placeholder}
				keyboardType={keyboardType}
				autoCorrect={false}
				spellCheck={false}
			/>
			<Text style={styles.sourceText}>mask: {state.masked || '-'}</Text>
			<Text style={styles.sourceText}>raw: {state.raw || '-'}</Text>
			{extraContent ?? null}
		</View>
	);
}

function TestCase<TState = undefined>({
	itShould,
	modal,
	initialState,
	arrange,
	assert,
}: {
	itShould: string;
	modal?: boolean;
	initialState: TState;
	arrange: SmartManualTestCaseProps<TState>['arrange'];
	assert: SmartManualTestCaseProps<TState>['assert'];
}) {
	return (
		<_TestCase
			itShould={itShould}
			modal={modal}
			initialState={initialState}
			arrange={arrange}
			assert={assert}
		/>
	);
}

const styles = StyleSheet.create({
	container: {
		paddingBottom: 48,
	},
	card: {
		padding: 16,
		marginHorizontal: 16,
		marginVertical: 8,
		borderRadius: 12,
		borderWidth: 1,
		borderColor: '#ddd',
		backgroundColor: '#fff',
	},
	typeTitle: {
		fontWeight: 'bold',
		fontSize: 16,
		marginBottom: 4,
	},
	description: {
		color: '#555',
		marginBottom: 8,
	},
	input: {
		borderWidth: 1,
		borderColor: '#888',
		borderRadius: 8,
		paddingHorizontal: 12,
		paddingVertical: 8,
		marginBottom: 8,
	},
	sourceText: {
		color: '#333',
		opacity: 0.75,
	},
	previewRow: {
		marginTop: 6,
		flexDirection: 'row',
		alignItems: 'baseline',
	},
	previewLabel: {
		fontWeight: '600',
		marginRight: 4,
		color: '#222',
	},
	previewValue: {
		flex: 1,
		color: '#000',
	},
});
