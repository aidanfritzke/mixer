-- EXPLAIN(human) c12
-- sync_2ff_tb tests that sync_2ff synchronizes input signals to its clkIn
-- 
-- INIT_VAL is set high initially and input test data is set low to differentiate power-up values on the flops vs the input

library ieee;
use ieee.std_logic_1164.all;

library vunit_lib;
context vunit_lib.vunit_context;

entity sync_2ff_tb is
  generic (
    runner_cfg : string
  );
end entity sync_2ff_tb;

architecture sync_2ff_tb of sync_2ff_tb is

  component sync_2ff is
    generic (
      width   : positive  := 1;
      initVal : std_logic := '0'
    );
    port (
      clkIn   : in  std_logic;
      asyncIn : in  std_logic_vector(width - 1 downto 0);
      syncOut : out std_logic_vector(width - 1 downto 0)
    );
  end component sync_2ff;

  constant CLK_PERIOD : time      := 10 ns;
  constant SYNC_WIDTH : positive  := 4;
  constant INIT_VAL   : std_logic := '1';

  signal clk       : std_logic := '0';
  signal asyncData : std_logic_vector(SYNC_WIDTH - 1 downto 0) := (others => '0');
  signal syncData  : std_logic_vector(SYNC_WIDTH - 1 downto 0);

begin

  clk <= not clk after CLK_PERIOD / 2;

  dut : sync_2ff
    generic map (
      width   => SYNC_WIDTH,
      initVal => INIT_VAL
    )
    port map (
      clkIn   => clk,
      asyncIn => asyncData,
      syncOut => syncData
    );

  -- EXPLAIN(human) c13
  -- mainProc holds test cases for the sync_2ff module
  -- The four test cases test that the correct value is seen at the output (syncOut => syncData) after 2 pos edges of the clock
  -- powerUp tests the power up value passing through the 2 flops
  -- latency tests a "1010" pattern passing thorugh the 2 flops
  -- pulseOnEdge tests a pulse spanning clock edge and meeting setup and hold time passing thorugh the 2 flops
  -- pulseBetweenEdges tests a pulse between clock edges is NOT seen passing thorugh the 2 flops
  -- These tests were chosen to ensure the correct state at powerup, data patterns pass through the flops correctly, and that the same pulse is either seen or not depending on where it falls relative to the clock edge
  --
  mainProc : process
    constant INIT_WORD : std_logic_vector(SYNC_WIDTH - 1 downto 0) := (others => INIT_VAL);
    constant ZEROS     : std_logic_vector(SYNC_WIDTH - 1 downto 0) := (others => '0');
    constant ONES      : std_logic_vector(SYNC_WIDTH - 1 downto 0) := (others => '1');
    constant PATTERN   : std_logic_vector(SYNC_WIDTH - 1 downto 0) := "1010";

    procedure waitEdges(count : positive) is
    begin
      for i in 1 to count loop
        wait until rising_edge(clk);
      end loop;
      wait for CLK_PERIOD / 4;
    end procedure waitEdges;

    procedure drivePulse(startDelay : time; pulseWidth : time) is
    begin
      wait for startDelay;
      asyncData <= ONES;
      wait for pulseWidth;
      asyncData <= ZEROS;
    end procedure drivePulse;
  begin
    test_runner_setup(runner, runner_cfg);
    while test_suite loop
      if run("powerUp") then
        check_equal(syncData, INIT_WORD, "power-up value before the first edge");
        waitEdges(1);
        check_equal(syncData, INIT_WORD, "power-up value after one edge");
        waitEdges(1);
        check_equal(syncData, ZEROS, "input reaches the output after two edges");
      elsif run("latency") then
        waitEdges(3);
        asyncData <= PATTERN;
        waitEdges(1);
        check_equal(syncData, ZEROS, "no change after one edge");
        waitEdges(1);
        check_equal(syncData, PATTERN, "every bit arrives after two edges");
      elsif run("pulseOnEdge") then
        waitEdges(3);
        drivePulse(5 * CLK_PERIOD / 8, CLK_PERIOD / 4);
        waitEdges(1);
        check_equal(syncData, ONES, "pulse that spans an edge is seen");
        waitEdges(1);
        check_equal(syncData, ZEROS, "pulse is seen for one cycle");
      elsif run("pulseBetweenEdges") then
        waitEdges(3);
        drivePulse(CLK_PERIOD / 8, CLK_PERIOD / 4);
        waitEdges(1);
        check_equal(syncData, ZEROS, "no change after one edge");
        waitEdges(1);
        check_equal(syncData, ZEROS, "pulse between edges is missed");
      end if;
    end loop;
    test_runner_cleanup(runner);
  end process mainProc;

end architecture sync_2ff_tb;
