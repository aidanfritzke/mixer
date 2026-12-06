-- EXPLAIN(human) c10
-- version control of the mixer fpga design by defining major, minor, and patch numbers in the format XXX.XXX.XXXXX

library ieee;
use ieee.std_logic_1164.all;
use ieee.numeric_std.all;

package mixer_version_pkg is

  constant FPGA_REV_MAJOR : natural range 0 to 255   := 1;
  constant FPGA_REV_MINOR : natural range 0 to 255   := 0;
  constant FPGA_REV_PATCH : natural range 0 to 65535 := 0;

  constant FPGA_REV : std_logic_vector(31 downto 0) :=
    std_logic_vector(to_unsigned(FPGA_REV_MAJOR, 8)) &
    std_logic_vector(to_unsigned(FPGA_REV_MINOR, 8)) &
    std_logic_vector(to_unsigned(FPGA_REV_PATCH, 16));

end package mixer_version_pkg;
