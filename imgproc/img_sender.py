
import socket
import struct
import argparse
import time
from pathlib import Path

# Configuração do protocolo
MAX_FRAGMENT_SIZE_BYTES = 1200
MAX_IMAGE_SIZE_BYTES = 1024 * 1024

# Formato do packet_header_t:
# uint32_t frame_id
# uint32_t total_size
# uint16_t fragment_id
# uint16_t total_fragments
#
# "<" = little-endian, sem padding.
HEADER_FORMAT = "<IIHH"
HEADER_SIZE = struct.calcsize(HEADER_FORMAT)


def send_image(image_path, host, port, frame_id, delay):
    image_path = Path(image_path)

    if not image_path.is_file():
        raise FileNotFoundError(f"Imagem não encontrada: {image_path}")

    # Lê o JPEG inteiro.
    image_data = image_path.read_bytes()
    total_size = len(image_data)

    if total_size == 0:
        raise ValueError("A imagem está vazia.")

    if total_size > MAX_IMAGE_SIZE_BYTES:
        raise ValueError("Imagem excede o limite de 1 MB.")

    # Calcula a quantidade de fragmentos.
    total_fragments = (
        total_size + MAX_FRAGMENT_SIZE_BYTES - 1
    ) // MAX_FRAGMENT_SIZE_BYTES

    if total_fragments > 65535:
        raise ValueError("Quantidade de fragmentos excede uint16_t.")

    print(f"Imagem: {image_path.name}")
    print(f"Tamanho: {total_size} bytes")
    print(f"Fragmentos: {total_fragments}")
    print(f"Destino: {host}:{port}")

    # Cria socket UDP.
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:

        for fragment_id in range(total_fragments):

            offset = fragment_id * MAX_FRAGMENT_SIZE_BYTES

            payload = image_data[
                offset : offset + MAX_FRAGMENT_SIZE_BYTES
            ]

            # Monta o cabeçalho.
            header = struct.pack(
                HEADER_FORMAT,
                frame_id,
                total_size,
                fragment_id,
                total_fragments
            )

            # Cabeçalho + payload.
            packet = header + payload

            sock.sendto(packet, (host, port))

            print(
                f"Enviado fragmento "
                f"{fragment_id + 1}/{total_fragments} "
                f"({len(payload)} bytes)"
            )

            if delay > 0:
                time.sleep(delay)

    print("Envio concluído!")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(
        description="Envia uma imagem JPEG fragmentada via UDP."
    )

    parser.add_argument(
        "image",
        help="Caminho da imagem JPEG"
    )

    parser.add_argument(
        "--host",
        required=True,
        help="IP da ESP32 receptora"
    )

    parser.add_argument(
        "--port",
        type=int,
        default=8889,
        help="Porta UDP de destino (padrão: 8889)"
    )

    parser.add_argument(
        "--frame-id",
        type=int,
        default=1,
        help="Identificador do frame"
    )

    parser.add_argument(
        "--delay",
        type=float,
        default=0.001,
        help="Intervalo entre pacotes em segundos (padrão: 1 ms)"
    )

    args = parser.parse_args()

    send_image(
        args.image,
        args.host,
        args.port,
        args.frame_id,
        args.delay
    )

