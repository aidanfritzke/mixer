-- EXPLAIN(human) c05
-- mixer_pkg_tb is a testbench that uses vunit to test the functions in mixer_pkg
-- checks are split into named test cases and not one process so that bugs will be reported in the test case they are found in
--
library ieee;
use ieee.std_logic_1164.all;
use ieee.numeric_std.all;

library vunit_lib;
context vunit_lib.vunit_context;

use work.mixer_pkg.all;

entity mixer_pkg_tb is
  generic (
    runner_cfg : string
  );
end entity mixer_pkg_tb;

architecture mixer_pkg_tb of mixer_pkg_tb is

  -- EXPLAIN(human) c06
  -- testFitsIn tests that the fitsIn function correctly reports whether or not argument 'x' fits in the target width. 
  --        FALSE if it does not fit (TRUE if width > x'length)
  -- These paticular values were chosen to test that fitsIn works with signed numbers by checking the edge cases of a 4 bit number
  --
  procedure testFitsIn is
    constant SLICE_SRC : signed(15 downto 0) := x"0700";
  begin
    check_true(fitsIn(to_signed(7, 8), 4), "7 fits in 4 bits");
    check_false(fitsIn(to_signed(8, 8), 4), "8 does not fit in 4 bits");
    check_true(fitsIn(to_signed(-8, 8), 4), "-8 fits in 4 bits");
    check_false(fitsIn(to_signed(-9, 8), 4), "-9 does not fit in 4 bits");
    check_true(fitsIn(to_signed(0, 8), 1), "0 fits in 1 bit");
    check_false(fitsIn(to_signed(1, 8), 1), "1 does not fit in 1 bit");
    check_true(fitsIn(to_signed(-1, 8), 1), "-1 fits in 1 bit");
    check_true(fitsIn(to_signed(-128, 8), 8), "same width always fits");
    check_true(fitsIn(to_signed(-128, 8), 12), "wider target always fits");
    check_true(fitsIn(SLICE_SRC(15 downto 8), 4), "slice not starting at bit 0");
  end procedure testFitsIn;

  -- EXPLAIN(human) c07
  -- testSatResize checks that the satResize function correctly resizes values and if larger than target width, assigns the largest possible value of the target width given the arguments sign bit
  -- 32 bits is the largest width checked because the largest width in the design is AUDIO_WIDTH at 32 bits
  -- 
  procedure testSatResize is
    constant ABOVE_32 : signed(39 downto 0) := shift_left(to_signed(1, 40), 33);
    constant BELOW_32 : signed(39 downto 0) := -ABOVE_32;
    constant MAX_32   : signed(31 downto 0) := (31 => '0', others => '1');
    constant MIN_32   : signed(31 downto 0) := (31 => '1', others => '0');
  begin
    check_equal(satResize(to_signed(20, 8), 6), 20, "in range: unchanged");
    check_equal(satResize(to_signed(31, 8), 6), 31, "largest 6-bit value");
    check_equal(satResize(to_signed(32, 8), 6), 31, "one above range: max");
    check_equal(satResize(to_signed(127, 8), 6), 31, "far above range: max");
    check_equal(satResize(to_signed(-32, 8), 6), -32, "smallest 6-bit value");
    check_equal(satResize(to_signed(-33, 8), 6), -32, "one below range: min");
    check_equal(satResize(to_signed(-128, 8), 6), -32, "far below range: min");
    check_equal(satResize(to_signed(-5, 8), 12), -5, "widening sign-extends");
    check_equal(satResize(ABOVE_32, 32), MAX_32, "40 to 32 bits: max");
    check_equal(satResize(BELOW_32, 32), MIN_32, "40 to 32 bits: min");
  end procedure testSatResize;

  -- EXPLAIN(human) c08
  -- testRoundShift tests that roundShift is correctly shifting while rounding to the nearest value, better for rounding with decimal numbers
  -- it checks that the rounding works as it should, for both positive and negative numbers, and that out of width answers saturate correctly
  -- 
  procedure testRoundShift is
  begin
    check_equal(roundShift(to_signed(13, 8), 0, 8), 13, "shift 0: unchanged");
    check_equal(roundShift(to_signed(5, 8), 2, 8), 1, "1.25 rounds down");
    check_equal(roundShift(to_signed(6, 8), 2, 8), 2, "1.5 rounds up");
    check_equal(roundShift(to_signed(7, 8), 2, 8), 2, "1.75 rounds up");
    check_equal(roundShift(to_signed(-6, 8), 2, 8), -1, "-1.5 rounds up");
    check_equal(roundShift(to_signed(-7, 8), 2, 8), -2, "-1.75 rounds down");
    check_equal(roundShift(to_signed(127, 8), 1, 8), 64, "rounding add at the top of the range");
    check_equal(roundShift(to_signed(127, 8), 1, 6), 31, "result saturates high");
    check_equal(roundShift(to_signed(-128, 8), 1, 6), -32, "result saturates low");
  end procedure testRoundShift;

  -- EXPLAIN(human) c09
  -- testConversions tests both convToAudio and audioToConv functions are correctly converting 24 bit conv sample to 32 bit audio and vice versa
  -- it checks that the conversion, rounding, and saturation is done correctly with positive and negative numbers
  -- while loop checks that a sample run through both functions comes back out bit exact per PR-08
  -- 
  procedure testConversions is
    constant CONV_MAX       : integer   := 2 ** (CONV_WIDTH - 1) - 1;
    constant CONV_MIN       : integer   := -(2 ** (CONV_WIDTH - 1));
    constant SCALE          : integer   := 2 ** (AUDIO_FRAC - CONV_FRAC);
    constant TWO_POINT_ZERO : audioWord := shift_left(to_signed(2, AUDIO_WIDTH), AUDIO_FRAC);
    constant SWEEP_STEP     : positive  := 4099;
    variable sampleVar      : integer   := CONV_MIN;
  begin
    check_equal(convToAudio(to_signed(1, CONV_WIDTH)), SCALE, "one LSB scales up");
    check_equal(convToAudio(to_signed(CONV_MIN, CONV_WIDTH)), CONV_MIN * SCALE, "-1.0 stays -1.0");
    check_equal(audioToConv(to_signed(SCALE / 2 - 1, AUDIO_WIDTH)), 0, "below half an LSB rounds down");
    check_equal(audioToConv(to_signed(SCALE / 2, AUDIO_WIDTH)), 1, "half an LSB rounds up");
    check_equal(audioToConv(TWO_POINT_ZERO), CONV_MAX, "2.0 saturates high");
    check_equal(audioToConv(-TWO_POINT_ZERO), CONV_MIN, "-2.0 saturates low");
    while sampleVar <= CONV_MAX loop
      check_equal(audioToConv(convToAudio(to_signed(sampleVar, CONV_WIDTH))), sampleVar,
                  "round trip is bit-exact");
      sampleVar := sampleVar + SWEEP_STEP;
    end loop;
    check_equal(audioToConv(convToAudio(to_signed(CONV_MAX, CONV_WIDTH))), CONV_MAX,
                "round trip is bit-exact at full scale");
  end procedure testConversions;

begin

  mainProc : process
  begin
    test_runner_setup(runner, runner_cfg);
    while test_suite loop
      if run("fitsIn") then
        testFitsIn;
      elsif run("satResize") then
        testSatResize;
      elsif run("roundShift") then
        testRoundShift;
      elsif run("conversions") then
        testConversions;
      end if;
    end loop;
    test_runner_cleanup(runner);
  end process mainProc;

end architecture mixer_pkg_tb;
