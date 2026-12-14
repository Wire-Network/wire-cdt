#!/usr/bin/env python3
"""Generate a native dispatch C++ file from a contract's ABI.

Reads the ABI JSON to extract action names, then emits a .cpp file with
an extern "C" apply() function that dispatches to the contract class methods.

Unlike SYSIO_DISPATCH, this generator:
  - Has no action count limit (SYSIO_DISPATCH is limited to ~32 by PP macros)
  - Supports non-void action return types (sets the action's return value)
  - Supports actions spread across multiple classes (e.g. sysio.system)

Like the WASM dispatcher, the generated apply() fails an action whose data holds bytes after its
arguments (sysio::internal_use_do_not_use::unpack_action_arguments) and an action name the ABI does
not list (sysio::reject_undefined_action).

An ABI does not list [[sysio::on_notify]] handlers, so each one is named with --notify-dispatch. A
notification no handler is named for does nothing.

Usage:
  python3 gen_native_dispatch.py --abi sysio.bios.abi \
    --contract-class "sysiobios::bios" --header "sysio.bios.hpp" \
    -o sysio.bios.native_dispatch.cpp

  # For contracts with actions on separate classes:
  python3 gen_native_dispatch.py --abi sysio.system.abi \
    --contract-class "sysiosystem::system_contract" \
    --header "sysio.system/sysio.system.hpp" \
    --extra-dispatch "sysiosystem::peer_keys:regpeerkey,delpeerkey,getpeerkeys" \
    --extra-dispatch "sysiosystem::trx_priority:addtrxp,deltrxp" \
    --notify-dispatch "sysio.opreg::processprod:onprocessprod" \
    -o sysio.system.native_dispatch.cpp
"""

import itertools
import json
import re
import sys
import argparse

# The contract of an on_notify("*::action") handler, which receives the action from any contract.
ANY_CONTRACT = '*'


def parse_extra_dispatch(specs):
    """Parse --extra-dispatch CLASS:action1,action2,... into a dict of action -> class.

    The class may contain :: (e.g. sysiosystem::peer_keys), so we split on the
    LAST colon to separate the class from the action list.
    """
    action_to_class = {}
    if not specs:
        return action_to_class
    for spec in specs:
        if ':' not in spec:
            print(f"Error: --extra-dispatch format is CLASS:action1,action2,...  got: {spec}",
                  file=sys.stderr)
            sys.exit(1)
        idx = spec.rfind(':')
        cls = spec[:idx]
        actions_str = spec[idx + 1:]
        for action in actions_str.split(','):
            action = action.strip()
            if action:
                action_to_class[action] = cls
    return action_to_class


def parse_notify_dispatch(specs):
    """Parse --notify-dispatch CONTRACT::ACTION:HANDLER into sorted (action, contract, handler) tuples.

    CONTRACT::ACTION is the argument of the handler's [[sysio::on_notify]]. The order is the WASM dispatcher's:
    by action, then contract, with ANY_CONTRACT after every named contract of that action.
    """
    notifies = []
    for spec in specs:
        match = re.fullmatch(r'([^:]+)::([^:]+):([^:]+)', spec)
        if not match:
            print(f"Error: --notify-dispatch format is CONTRACT::ACTION:HANDLER  got: {spec}", file=sys.stderr)
            sys.exit(1)
        contract, action, handler = match.groups()
        notifies.append((action, contract, handler))
    return sorted(notifies, key=lambda n: (n[0], n[1] == ANY_CONTRACT, n[1]))


def notify_case_block(notifies, cls):
    """The cases of apply()'s switch over the action name of a notification, calling handlers of `cls`."""
    lines = []
    for action, handlers in itertools.groupby(notifies, key=lambda n: n[0]):
        lines.append(f'         case sysio::name("{action}").value:')
        lines.append('            switch (code) {')
        for _, contract, handler in handlers:
            label = 'default' if contract == ANY_CONTRACT else f'case sysio::name("{contract}").value'
            lines.append(f'            {label}:')
            lines.append(f'               sysio::native_dispatch::execute(receiver, code, &{cls}::{handler});')
            lines.append('               break;')
        lines.append('            }')
        lines.append('            break;')
    return '\n'.join(lines)


def main():
    parser = argparse.ArgumentParser(
        description='Generate native dispatch C++ from contract ABI')
    parser.add_argument('--abi', required=True,
                        help='Path to the contract .abi JSON file')
    parser.add_argument('--contract-class', required=True,
                        help='Fully qualified C++ class (e.g. "sysiobios::bios")')
    parser.add_argument('--header', required=True, action='append',
                        help='Contract header to #include (can be repeated)')
    parser.add_argument('--extra-dispatch', action='append', default=[],
                        help='Route actions to a different class: CLASS:action1,action2,...')
    parser.add_argument('--notify-dispatch', action='append', default=[],
                        help='Route a notification to a handler of the contract class: CONTRACT::ACTION:HANDLER')
    parser.add_argument('-o', '--output', required=True,
                        help='Output .cpp file path')
    args = parser.parse_args()

    with open(args.abi, 'r') as f:
        abi = json.load(f)

    actions = [a['name'] for a in abi.get('actions', [])]
    notifies = parse_notify_dispatch(args.notify_dispatch)
    if not actions and not notifies:
        print(f"Error: no actions found in {args.abi}", file=sys.stderr)
        sys.exit(1)

    default_cls = args.contract_class
    overrides = parse_extra_dispatch(args.extra_dispatch)

    # Generate switch cases for each action
    cases = []
    for action in sorted(actions):
        cls = overrides.get(action, default_cls)
        cases.append(
            f'         case sysio::name("{action}").value:\n'
            f'            sysio::native_dispatch::execute(receiver, code, &{cls}::{action});\n'
            f'            break;'
        )
    case_block = '\n'.join(cases)

    # A notification: the receiver is told of another contract's action.
    notify_block = ''
    if notifies:
        notify_block = (
            '      } else {\n'
            '         switch (action) {\n'
            f'{notify_case_block(notifies, default_cls)}\n'
            '         }\n'
        )

    includes = '\n'.join(f'#include "{h}"' for h in args.header)

    content = (
        '// Auto-generated by gen_native_dispatch.py — do not edit.\n'
        '// Native dispatch wrapper: provides the apply() entry point that\n'
        '// sysio_codegen would normally generate during WASM compilation.\n'
        '\n'
        f'{includes}\n'
        '#include <sysio/dispatcher.hpp>\n'
        '#include <sysio/action.h>\n'
        '\n'
        '#include <tuple>\n'
        '#include <type_traits>\n'
        '#include <vector>\n'
        '\n'
        '// Calls an action or notification handler as the WASM dispatcher does. A failed assertion is an exception\n'
        '// here, so what this allocates must free itself.\n'
        'namespace sysio::native_dispatch {\n'
        '   template<typename Handler, typename T, typename R, typename... Args>\n'
        '   void call(name self, name code, Handler handler) {\n'
        '      std::vector<char> data(action_data_size());\n'
        '      if (!data.empty())\n'
        '         read_action_data(data.data(), data.size());\n'
        '      datastream<const char*> ds(data.data(), data.size());\n'
        '      auto args = internal_use_do_not_use::unpack_action_arguments<Args...>(ds, self, code);\n'
        '      T instance(self, code, ds);\n'
        '      if constexpr (std::is_void_v<R>) {\n'
        '         std::apply([&](auto&... a) { (instance.*handler)(a...); }, args);\n'
        '      } else {\n'
        '         auto result = std::apply([&](auto&... a) { return (instance.*handler)(a...); }, args);\n'
        '         auto packed = pack(result);\n'
        '         ::set_action_return_value(packed.data(), packed.size());\n'
        '      }\n'
        '   }\n'
        '\n'
        '   template<typename T, typename R, typename... Args>\n'
        '   void execute(uint64_t receiver, uint64_t code, R (T::*handler)(Args...)) {\n'
        '      call<decltype(handler), T, R, Args...>(name(receiver), name(code), handler);\n'
        '   }\n'
        '\n'
        '   template<typename T, typename R, typename... Args>\n'
        '   void execute(uint64_t receiver, uint64_t code, R (T::*handler)(Args...) const) {\n'
        '      call<decltype(handler), T, R, Args...>(name(receiver), name(code), handler);\n'
        '   }\n'
        '}\n'
        '\n'
        'extern "C" {\n'
        '   [[sysio::wasm_entry]]\n'
        '   void apply(uint64_t receiver, uint64_t code, uint64_t action) {\n'
        '      if (code == receiver) {\n'
        '         switch (action) {\n'
        f'{case_block}\n'
        '         default:\n'
        '            sysio::reject_undefined_action(sysio::name(receiver), sysio::name(action));\n'
        '            break;\n'
        '         }\n'
        f'{notify_block}'
        '      }\n'
        '   }\n'
        '}\n'
    )

    with open(args.output, 'w') as f:
        f.write(content)


if __name__ == '__main__':
    main()
