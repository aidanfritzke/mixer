## 1.0 VSG Standards

VHDL-2008, numeric_std only.
Lowercase keywords, 2-space indents
One entity per file, with the file named after the entity.
One entity is one design module. (i.e. a UART, a FIFO, etc)
snake_case: file name, packages
Architecture names should mirror file name.
Testbench names should mirror the file name it is testing, with _tb at the end.
UPPER_SNAKE_CASE: constant
camelCase: signal, generic, type, variable, process, enumeration literals, ports, instance labels and record fields
camelCase name suffixes: In/Out on ports (last suffix if multiple apply), Var on variables, Proc on processes, R on signals that are registered
Synchronous, active-high resets for control registers, data registers have no reset.
Always declare components.
Design for reuse. 
Follow good composable design practices. 
Use standardized interfaces. 
