`timescale 1ns/1ps
module tb_temporizador;
reg clk=0; always #5 clk=~clk;
reg resetn=0;
wire [31:0] ms;
temporizador_ms #(.CLK_HZ(10000)) dut(clk,resetn,ms);
initial begin
 repeat(2) @(negedge clk);resetn=1;
 repeat(10) @(negedge clk);if(ms!==1)$fatal(1,"1ms tick incorrect");
 repeat(90) @(negedge clk);if(ms!==10)$fatal(1,"10ms tick incorrect");
 resetn=0;@(negedge clk);if(ms!==0)$fatal(1,"reset incorrect");
 $display("PASS: original temporizador_ms divider and reset");$finish;
end
endmodule
