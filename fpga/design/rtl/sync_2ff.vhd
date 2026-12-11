-- EXPLAIN(human) c11
-- sync_2ff.vhd implements a double flop synchronizer to accept  asynchronous signals from off chip
-- every off chip async input needs this module to ensure that input pulses are synchronized to clkIn
-- A pulse is seen if it is present at a rising edge of clkIn with setup and hold time met. A pulse that falls entirely between two edges is missed.
-- syncOut changes on the second rising edge after the first flop captures the change. That is 1 to 2 clock periods after the input changes. It can be up to 3 periods if the first flop goes metastable and settles to the old value, which delays the capture by one edge.
--

library ieee;
use ieee.std_logic_1164.all;

entity sync_2ff is
  generic (
    width   : positive  := 1;
    initVal : std_logic := '0'
  );
  port (
    clkIn   : in  std_logic;
    asyncIn : in  std_logic_vector(width - 1 downto 0);
    syncOut : out std_logic_vector(width - 1 downto 0)
  );
end entity sync_2ff;

architecture sync_2ff of sync_2ff is

  signal stage1R : std_logic_vector(width - 1 downto 0) := (others => initVal);
  signal stage2R : std_logic_vector(width - 1 downto 0) := (others => initVal);

  attribute ASYNC_REG : string;
  attribute ASYNC_REG of stage1R : signal is "TRUE";
  attribute ASYNC_REG of stage2R : signal is "TRUE";

begin

  syncProc : process (clkIn)
  begin
    if rising_edge(clkIn) then
      stage1R <= asyncIn;
      stage2R <= stage1R;
    end if;
  end process syncProc;

  syncOut <= stage2R;

end architecture sync_2ff;
