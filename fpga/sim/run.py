"""FPGA regression (VR-02): every unit testbench, and later the system test.

Usage, from any directory:
    python fpga/sim/run.py            run every test
    python fpga/sim/run.py -p 4       run tests on 4 threads
    python fpga/sim/run.py "*mixer_pkg_tb*" -v
                                      run one testbench with full output
"""
# EXPLAINED(human) c02
# run.py uses vunit to run the VHDL testbenches written for each RTL module
# this script allows for automated regression testing 
from pathlib import Path
from vunit import VUnit, VUnitCLI
SIM_DIR = Path(__file__).resolve().parent
RTL_DIR = SIM_DIR.parent / "design" / "rtl"
TB_DIR = SIM_DIR / "tb"
cli = VUnitCLI()
cli.parser.set_defaults(output_path=str(SIM_DIR / "vunit_out"))
vu = VUnit.from_args(args=cli.parse_args(), compile_builtins=False)
vu.add_vhdl_builtins()
lib = vu.add_library("mixer_lib")
lib.add_source_files(RTL_DIR / "*.vhd")
lib.add_source_files(TB_DIR / "*.vhd", allow_empty=True)
vu.main()
