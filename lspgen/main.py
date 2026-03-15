import models
from models import (RootModel, MetaModel, BaseTypes, Type, BaseType,
                    ArrayType, ReferenceType, OrType, Structure, StructureLiteralType, 
                    StructureLiteral, TupleType, Property, StringLiteralType,
                    MapType, TypeAlias, Enumeration, Name)
import json
import os
import io

script_dir = os.path.dirname(os.path.abspath(__file__))

metamodel_path = os.path.join(script_dir, 'metaModel.json')
# Ваш исходный JSON (строка или файл)
with open(metamodel_path) as f:
  raw_json = f.read()

# 1. Либо парсим сразу строку:

base_type_mapping = {
  BaseTypes.URI.value: "std::string",
  BaseTypes.DocumentUri.value: "std::string",
  BaseTypes.integer.value: "int32_t",
  BaseTypes.uinteger.value: "uint32_t",
  BaseTypes.decimal.value: "uint8_t",
  BaseTypes.RegExp.value: "std::string",
  BaseTypes.string.value: "std::string",
  BaseTypes.boolean.value: "bool",
  BaseTypes.null.value: "std::nullptr_t",
}

for item in BaseTypes:
  if item.value not in base_type_mapping:
    raise RuntimeError(f"no mapping for base type {item.value}")

from typing import TextIO

class Output:
  def __init__(self, name):
    self.output = io.StringIO()
    self.lvl = 0
    self.referenced = set()
    self.name = name

  def write(self, arg):
    print(self.lvl*"  ", arg, file=self.output, sep="")


  def format_items(self, items: list[Type], type_name: str):
    fmt_items = []
    for i, item in enumerate(items):
      item_name = type_name if i == 0 else f"{type_name}_{i}"
      fmt_items.append(self.format_type(item, name=item_name))
    return ", ".join(fmt_items)

  def format_type(self, tp: Type, optional: bool = False, name: str | None = None):
    if optional:
      return f"std::optional<{self.format_type(tp, name=name)}>"
    if isinstance(tp.root, BaseType):
      return base_type_mapping[tp.root.name.value]
    if isinstance(tp.root, ArrayType):
      element_type_name = name[:-1] if name.endswith('s') else name
      return f"std::vector<{self.format_type(tp.root.element, name=element_type_name)}>"
    if isinstance(tp.root, ReferenceType):
      self.referenced.add(tp.root.name)
      return tp.root.name
    if isinstance(tp.root, OrType):
      return f"std::variant<{self.format_items(tp.root.items, name)}>"
    if isinstance(tp.root, StructureLiteralType):
      structure_name = name[0].upper() + name[1:]
      structure: StructureLiteral = tp.root.value
      self.write(f"struct {structure_name} {{")
      for property in structure.properties:
        self.write(self.format_property(property))
      self.write(f"}};")
      return f"{structure_name}"
    if isinstance(tp.root, TupleType):
      return f"std::tuple<{self.format_items(tp.root.items, name)}>"
    
    if isinstance(tp.root, StringLiteralType):
      return f"static constexpr std::string_view {name} = \"{tp.root.value}\""
    
    if isinstance(tp.root, MapType):
      key_t = ""
      if isinstance(tp.root.key.root, ReferenceType):
        key_t = tp.root.key.root.name
        self.referenced.add(tp.root.key.root.name)
      else:
        key_t = base_type_mapping[tp.root.key.root.name.value]
      self.lvl += 1
      value_t = self.format_type(tp.root.value, name=name)
      self.lvl -= 1
      return f"std::unordered_map<{key_t}, {value_t}>"

    return f"{tp}"

  def format_property(self, property: Property):
    # self referenced
    if isinstance(property.type.root, ReferenceType) \
      and property.type.root.name == structure.name:
      return f"  std::unique_ptr<{structure.name}> {property.name};"
    self.lvl += 1
    tp = self.format_type(property.type, property.optional, property.name)
    self.lvl -= 1
    if isinstance(property.type.root, StringLiteralType):
      return f"  {tp};"
    return f"  {tp} {property.name};"

  def format_base(self, extends: list[Type] | None):
    if not extends: return ""
    return f": {', '.join(map(self.format_type, extends))} "

  def format_structure(self, structure: Structure):
    self.write(f"struct {structure.name} {self.format_base(structure.extends)}{{")
    for property in structure.properties:
      self.write(self.format_property(property))
    self.write(f"}};\n")

  def format_self_referenced(self, ref: ReferenceType):
    return f"std::unique_ptr<{ref.name}>"

  def format_alias(self, alias: TypeAlias):
    self.write(f"using {alias.name} = {self.format_type(alias.type, name='_' + alias.name)};")
    
  def format_enumeration(self, enum: Enumeration):
    if enum.type.name in (Name.integer, Name.uinteger):
      self.write(f"enum struct {enum.name} : {base_type_mapping[enum.type.name.value]} {{")
      for val in enum.values:
        valueName = val.name[0].upper() + val.name[1:]
        self.write(f"  {valueName} = {int(val.value)},")
      self.write(f"}};")
    elif enum.type.name == Name.string:
      self.format_str_enum(enum)
      return
      self.write(f"using {enum.name} = std::string;")
      self.write(f"namespace {enum.name}Value {{")
      for val in enum.values:
        valueName = val.name[0].upper() + val.name[1:]
        self.write(f"  static const std::string {valueName} = \"{val.value}\";")
      self.write(f"}};")
    
  def format_str_enum(self, enum: Enumeration):
    self.write(f"struct {enum.name} {{")
    for val in enum.values:
      valueName = val.name[0].upper() + val.name[1:]
      self.write(f"  static const {enum.name} {valueName};")
    self.write("  operator std::string_view() const { return value; }")
    self.write(" private:")
    self.write(f"  {enum.name}(std::string_view value) : value{{value}} {{}}")
    self.write(f"  std::string_view value;")
    self.write(f"}};")
    for val in enum.values:
      valueName = val.name[0].upper() + val.name[1:]
      self.write(f"inline const {enum.name} {enum.name}::{valueName}{{\"{val.value}\"}};")


# try:
meta_model = MetaModel.model_validate_json(raw_json)

json_lib, json_t = "nlohmann/json.hpp", "nlohmann::json"
print("#include <cstdint>")
print("#include <string>")
print("#include <string_view>")
print("#include <optional>")
print("#include <vector>")
print("#include <variant>")
print("#include <tuple>")
print("#include <unordered_map>")
print()
print(f"#include \"{json_lib}\"")
print()
print()

print(f"using LSPAny = {json_t};")
print()
print()

declared: set[str] = set()
ready: list[Output] = []
pending: list[Output] = []

declared.add("LSPAny")
for structure in meta_model.structures + meta_model.typeAliases + meta_model.enumerations:
  if structure.name in declared:
    continue
  out = Output(structure.name)
  if isinstance(structure, Structure):
    out.format_structure(structure)
  elif isinstance(structure, TypeAlias):
    out.format_alias(structure)
  elif isinstance(structure, Enumeration):
    out.format_enumeration(structure)
  out.referenced.discard(structure.name)

  out.referenced = out.referenced.difference(declared)
  if out.referenced:
    pending.append(out)
    continue

  ready.append(out)
  while ready:
    for elem in ready:
      print(elem.output.getvalue())
      declared.add(elem.name)
    ready = []

    for elem in pending:
      elem.referenced = elem.referenced.difference(declared)
      if not elem.referenced:
        ready.append(elem)
        pending.remove(elem)

print(*list(map(lambda x: f"{x.name}: {x.referenced}\n", pending)))

    # Теперь у вас есть полноценный объект с подсказками типов!
    # print(data_object.name) 
    # print(data_object.age)
    
# except Exception as e:
#     print(f"Ошибка: данные не соответствуют схеме! {e}")
