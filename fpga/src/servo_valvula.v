// PWM posicional para la maqueta. mandos[1] alto solicita abrir.
module servo_valvula #(
    parameter integer CLK_HZ = 50000000,
    // Calibrar el brazo con ABIERTA_US como referencia vertical hacia abajo.
    parameter integer CERRADA_US = 1000,
    parameter integer ABIERTA_US = 2000
) (
    input wire clk,
    input wire resetn,
    input wire [1:0] mandos,
    output wire [1:0] salidas
);
    // CLK_HZ debe ser un múltiplo entero de 1 MHz.
    localparam integer PERIODO = CLK_HZ / 50;
    localparam integer BITS = $clog2(PERIODO);
    localparam [BITS-1:0] FIN_PERIODO = PERIODO - 1;
    localparam [BITS-1:0] FIN_CERRADA = (CLK_HZ / 1000000) * CERRADA_US - 1;
    localparam [BITS-1:0] FIN_ABIERTA = (CLK_HZ / 1000000) * ABIERTA_US - 1;

    reg [BITS-1:0] ciclo;
    reg abrir_trama;
    reg pwm;
    wire [BITS-1:0] fin_pulso = abrir_trama ? FIN_ABIERTA : FIN_CERRADA;

    assign salidas = {pwm, mandos[0]};

    always @(posedge clk) begin
        if (!resetn) begin
            ciclo <= FIN_PERIODO;
            abrir_trama <= 1'b0;
            pwm <= 1'b0;
        end else if (ciclo == FIN_PERIODO) begin
            ciclo <= 0;
            // Ambos bloques usan FCLK_CLK0. Muestrear al comenzar el período.
            abrir_trama <= mandos[1];
            pwm <= 1'b1;
        end else begin
            ciclo <= ciclo + 1'b1;
            if (ciclo == fin_pulso)
                pwm <= 1'b0;
        end
    end
endmodule
