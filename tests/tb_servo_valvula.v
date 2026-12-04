`timescale 1ns/1ps
module tb_servo_valvula;
    reg clk = 0;
    reg resetn = 0;
    reg [1:0] mandos = 0;
    wire [1:0] salidas;
    time inicio;

    always #10 clk = ~clk;
    servo_valvula dut(clk, resetn, mandos, salidas);

    initial begin
        repeat (2) @(negedge clk);
        if (salidas[1] !== 1'b0) $fatal(1, "PWM activo durante reset");
        resetn = 1;

        @(posedge salidas[1]);
        inicio = $time;
        #500000 mandos = 2'b11;
        #1;
        if (salidas[0] !== 1'b1) $fatal(1, "El buzzer no sigue su mando");
        @(negedge salidas[1]);
        if ($time - inicio != 1000000) $fatal(1, "Pulso de cierre incorrecto");

        @(posedge salidas[1]);
        if ($time - inicio != 20000000) $fatal(1, "Periodo PWM incorrecto");
        inicio = $time;
        #500000 mandos = 2'b00;
        #1;
        if (salidas[0] !== 1'b0) $fatal(1, "El buzzer no se apaga");
        @(negedge salidas[1]);
        if ($time - inicio != 2000000) $fatal(1, "Pulso de apertura incorrecto");

        @(posedge salidas[1]);
        if ($time - inicio != 20000000) $fatal(1, "Periodo al cerrar incorrecto");
        inicio = $time;
        @(negedge salidas[1]);
        if ($time - inicio != 1000000) $fatal(1, "No regresó al pulso de cierre");

        @(posedge salidas[1]);
        @(negedge clk) resetn = 0;
        @(negedge clk);
        if (salidas[1] !== 1'b0) $fatal(1, "Reset no apaga el PWM");
        $display("PASS: PWM 50 Hz, cierre 1000 us, apertura 2000 us, buzzer y reset");
        $finish;
    end

    initial begin
        #65000000;
        $fatal(1, "No se recibieron los pulsos esperados");
    end
endmodule
