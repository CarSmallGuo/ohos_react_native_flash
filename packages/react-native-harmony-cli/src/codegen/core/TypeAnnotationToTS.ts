import {
  ArrayTypeAnnotation,
  BooleanLiteralTypeAnnotation,
  BooleanTypeAnnotation,
  DoubleTypeAnnotation,
  FloatTypeAnnotation,
  Int32TypeAnnotation,
  MixedTypeAnnotation,
  NativeModuleTypeAnnotation,
  Nullable,
  NumberLiteralTypeAnnotation,
  ObjectTypeAnnotation,
  PropTypeAnnotation,
  ReservedPropTypeAnnotation,
  ReservedTypeAnnotation,
  StringLiteralTypeAnnotation,
  StringTypeAnnotation,
  UnsafeAnyTypeAnnotation,
} from '@react-native/codegen/lib/CodegenSchema';

/** Component Prop 中的枚举类型（CodegenSchema 中未单独导出） */
type StringEnumTypeAnnotation = {
  readonly type: 'StringEnumTypeAnnotation';
  readonly options: readonly string[];
};

type Int32EnumTypeAnnotation = {
  readonly type: 'Int32EnumTypeAnnotation';
  readonly options: readonly number[];
};

export type TypeAnnotation =
  | BooleanTypeAnnotation
  | BooleanLiteralTypeAnnotation
  | StringTypeAnnotation
  | StringLiteralTypeAnnotation
  | DoubleTypeAnnotation
  | FloatTypeAnnotation
  | Int32TypeAnnotation
  | NumberLiteralTypeAnnotation
  | ReservedPropTypeAnnotation
  | ReservedTypeAnnotation
  | StringEnumTypeAnnotation
  | Int32EnumTypeAnnotation
  | MixedTypeAnnotation
  | ArrayTypeAnnotation<TypeAnnotation>
  | NativeModuleTypeAnnotation
  | Nullable<NativeModuleTypeAnnotation>
  | ObjectTypeAnnotation<TypeAnnotation>
  | UnsafeAnyTypeAnnotation;

export class TypeAnnotationToTS {
  constructor(private aliasPrefix: string = '') {}

  convert(typeAnnotation: TypeAnnotation | undefined): string {
    if (!typeAnnotation) {
      return 'unknown';
    }
    switch (typeAnnotation.type) {
      case 'BooleanTypeAnnotation':
        return 'boolean';
      case 'DoubleTypeAnnotation':
        return 'number';
      case 'FloatTypeAnnotation':
        return 'number';
      case 'Int32EnumTypeAnnotation':
        return typeAnnotation.options.join(' | ');
      case 'Int32TypeAnnotation':
        return 'number';
      case 'MixedTypeAnnotation':
        return 'unknown';
      case 'ReservedTypeAnnotation':
        switch (typeAnnotation.name) {
          case 'RootTag':
            return 'Tag';
          default:
            return 'unknown';
        }
      case 'ReservedPropTypeAnnotation':
        switch (typeAnnotation.name) {
          case 'ColorPrimitive':
            return 'ColorValue';
          case 'DimensionPrimitive':
            return 'unknown';
          case 'EdgeInsetsPrimitive':
            return 'unknown';
          case 'ImageRequestPrimitive':
            return 'unknown';
          case 'ImageSourcePrimitive':
            return 'unknown';
          case 'PointPrimitive':
            return 'unknown';
          default:
            return 'unknown';
        }
      case 'StringEnumTypeAnnotation':
        return typeAnnotation.options
          .map((option) => {
            if (typeof option !== 'string') {
              return option;
            }
            return wrapWithQuotes(option);
          })
          .join(' | ');
      case 'StringTypeAnnotation':
        return 'string';
      case 'FunctionTypeAnnotation':
        const { params, returnTypeAnnotation } = typeAnnotation;
        const stringifiedArgs = params
          .map(
            (param) =>
              `${param.name}: ${this.convert(param.typeAnnotation as TypeAnnotation)}`
          )
          .join(', ');
        return `(${stringifiedArgs}) => ${this.convert(returnTypeAnnotation as TypeAnnotation)}`;

      case 'EnumDeclaration':
        return typeAnnotation.name;
      case 'GenericObjectTypeAnnotation':
        return 'Object';
      case 'TypeAliasTypeAnnotation':
        return this.aliasPrefix + typeAnnotation.name;
      case 'UnionTypeAnnotation':
        return this.convertUnionMemberAnnotation(typeAnnotation.types as TypeAnnotation[]);
      case 'NumberTypeAnnotation':
        return 'number';
      case 'NullableTypeAnnotation':
        return `null | ${this.convert(typeAnnotation.typeAnnotation as TypeAnnotation)}`;
      case 'ObjectTypeAnnotation':
        return this.convertObjectTypeAnnotation(typeAnnotation);
      case 'PromiseTypeAnnotation':
        return `Promise<${this.convert(typeAnnotation.elementType as TypeAnnotation)}>`;
      case 'VoidTypeAnnotation':
        return 'void';
      case 'ArrayTypeAnnotation':
        return `${this.convert(typeAnnotation.elementType as TypeAnnotation)}[]`;
      case 'AnyTypeAnnotation':
        return 'unknown';
      case 'StringLiteralTypeAnnotation':
        return wrapWithQuotes(typeAnnotation.value);
      case 'NumberLiteralTypeAnnotation':
        return String(typeAnnotation.value);
      case 'BooleanLiteralTypeAnnotation':
        return typeAnnotation.value ? 'true' : 'false';
      default:
        return 'unknown';
    }
  }

  private convertUnionMemberAnnotation(typeAnnotations: TypeAnnotation[]) : string {
    switch (typeAnnotations[0].type) {
      case 'NumberLiteralTypeAnnotation':
        return 'number';
      case 'ObjectTypeAnnotation':
        return 'Object';
      case 'StringLiteralTypeAnnotation':
        return 'string';
    }
    return 'unknown';
  }

  private convertObjectTypeAnnotation(
    objectTypeAnnotation: ObjectTypeAnnotation<TypeAnnotation>
  ): string {
    const props = objectTypeAnnotation.properties
      .map((prop) => {
        const maybeOptionalSymbol = prop.optional ? '?' : '';
        return `${prop.name}${maybeOptionalSymbol}: ${this.convert(
          prop.typeAnnotation as TypeAnnotation
        )}`;
      })
      .join(', ');
    if (props.length === 0) {
      return '{}';
    }
    return `{${props}}`;
  }
}

export function getStringifiedTSDefaultValueFromPropTypeAnnotation(
  propTypeAnnotation: PropTypeAnnotation
): string | null {
  if ('default' in propTypeAnnotation && propTypeAnnotation.default !== null) {
    if (typeof propTypeAnnotation.default === 'string') {
      return wrapWithQuotes(propTypeAnnotation.default);
    }
    return String(propTypeAnnotation.default);
  }
  return null;
}

export function wrapWithQuotes(str: string): string {
  if (str.includes("'")) {
    return `"${str}"`;
  } else {
    return `'${str}'`;
  }
}
