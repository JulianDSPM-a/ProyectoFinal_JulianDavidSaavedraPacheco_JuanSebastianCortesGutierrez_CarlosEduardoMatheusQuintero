// Reloj de 1 ms para el PS. Maqueta educativa.
module temporizador_ms #(
    parameter integer CLK_HZ = 50000000
)(
    input wire clk,
    input wire resetn,
    output reg [31:0] tiempo_ms
);
    // CLK_HZ debe ser multiplo entero de 1000 y >= 1000.
    localparam integer CICLOS_MS = CLK_HZ / 1000;
    localparam integer BITS = (CICLOS_MS <= 1) ? 1 : $clog2(CICLOS_MS);
    reg [BITS-1:0] contador;

    always @(posedge clk) begin
        if (!resetn) begin
            contador <= 0;
            tiempo_ms <= 0;
        end else if (tiempo_ms != 32'hFFFFFFFF) begin
            if (contador == CICLOS_MS - 1) begin
                contador <= 0;
                tiempo_ms <= tiempo_ms + 1;
            end else begin
                contador <= contador + 1;
            end
        end
    end
endmodule
