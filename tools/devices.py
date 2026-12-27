"""Read-only macOS USB inventory. Does not open serial ports or reset the board."""
import glob, re, subprocess
tree = subprocess.check_output(["ioreg","-p","IOUSB","-l","-w0"],text=True)
for node in tree.split("+-o ")[1:]:
    name=node.split("  <")[0]
    ids=[re.search(r'"'+key+r'" = (\d+)',node) for key in ("idVendor","idProduct")]
    if all(ids): print(":".join(f"{int(i[1]):04x}" for i in ids),name)
    elif "IOUSBHostDevice" in node.splitlines()[0]: print(name)
print("USB serial ports:", sorted(glob.glob("/dev/cu.usb*")))
