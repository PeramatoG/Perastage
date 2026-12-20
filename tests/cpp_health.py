"""Syntax measurements for the Linux extension of the source-size check."""

from collections import Counter, defaultdict
from pathlib import Path

import tree_sitter_cpp
from tree_sitter import Language, Parser, Query, QueryCursor


LANGUAGE = Language(tree_sitter_cpp.language())
# C++ direct initialization such as Context ctx(Service::Get()) can parse
# as a local function declaration. Include that syntactic form as well.
QUERY = Query(LANGUAGE, """
(function_definition body: (compound_statement)) @function
(call_expression function: (qualified_identifier) @service arguments: (argument_list) @args)
(compound_statement
  (declaration declarator: (function_declarator parameters: (parameter_list
    (parameter_declaration type: (qualified_identifier) @service
      declarator: (abstract_function_declarator parameters: (parameter_list) @args))))))
""")
FUNCTION_LIMIT = 200
BASELINE = Path(__file__).with_name("cpp_health_baseline.json")


def measure(parser, source):
    """Count definitions by physical span and direct zero-argument service calls."""
    functions = defaultdict(list)
    calls = Counter()
    tree = parser.parse(source)
    for _, captures in QueryCursor(QUERY).matches(tree.root_node):
        if "function" in captures:
            node = captures["function"][0]
            lines = node.end_point.row - node.start_point.row + 1
            if lines <= FUNCTION_LIMIT:
                continue
            decl = node.child_by_field_name("declarator")
            while decl and decl.type != "function_declarator":
                decl = decl.child_by_field_name("declarator")
            name = decl.child_by_field_name("declarator") if decl else None
            key = name.text.decode() if name else "<unnamed>"
            functions[key].append(lines)
        else:
            args = captures["args"][0]
            if any(child.type != "comment" for child in args.named_children):
                continue
            service = captures["service"][0]
            parts = [part.strip() for part in service.text.decode().split("::")]
            if len(parts) < 2:
                continue
            if (parts[-1] in {"Get", "Instance", "GetInstance"} and
                    not parts[-2].startswith("wx")):
                calls["::".join(parts[-2:])] += 1

    # Compare overloads individually so one shorter body cannot offset another.
    metrics = dict(calls)
    for name, sizes in functions.items():
        for index, lines in enumerate(sorted(sizes, reverse=True), 1):
            suffix = "" if index == 1 else f" #{index}"
            metrics[f"lines {name}{suffix}"] = lines
    return metrics


def audit_cpp(root, files, baseline):
    """Each entry is an exact snapshot. Require a reviewed diff in either direction."""
    if not isinstance(baseline, dict):
        raise ValueError("expected a C++ baseline object keyed by source path")
    parser = Parser(LANGUAGE)
    errors = []
    for path in sorted(set(files) | set(baseline)):
        expected = baseline.get(path, {})
        if not isinstance(expected, dict) or (path in baseline and not expected):
            raise ValueError(f"{path}: expected a non-empty metric map")
        actual = measure(parser, (root / path).read_bytes()) if path in files else {}
        for key in sorted(expected.keys() | actual.keys()):
            old = expected.get(key)
            if key in expected and (type(old) is not int or old <= 0):
                raise ValueError(f"{path}: invalid baseline for {key}")
            new = actual.get(key)
            if path.startswith("gui/") and key == "ConfigManager::Get" and new:
                errors.append(f"{path}: direct ConfigManager::Get is forbidden in GUI code")
                continue
            if old == new:
                continue
            limit = old or (FUNCTION_LIMIT if key.startswith("lines ") else 0)
            if new is not None and new > limit:
                action = "extract a responsibility or pass a narrow dependency; justify any exception in review"
            else:
                action = "verify the reduction and tighten or remove the entry in cpp_health_baseline.json"
            errors.append(f"{path}: {key} = {new if new is not None else 'below threshold or absent'} "
                          f"(limit {limit}); {action}")
    return errors
