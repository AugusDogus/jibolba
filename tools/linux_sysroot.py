#!/usr/bin/env python3
"""linux_sysroot.py FOLDER: puts the headers and libraries of an older Linux (x86-64) there, against which a program is built that shall run on the
distributions of other people: the C library of 2018 (glibc 2.28) with GCC 13's C++ library, both from AlmaLinux 8, and what SDL looks at of a desktop, from
AlmaLinux 9. For cmake/toolchains/linux-x86_64.cmake. The packages come from AlmaLinux's archive of finished releases, which does not change any more, and are
checked by their SHA-256. 78 MB are downloaded, 230 MB are unpacked by CMake; no root is needed, and no script of a package runs."""
import hashlib
import os
import shutil
import subprocess
import sys
import urllib.parse
import urllib.request
from concurrent.futures import ThreadPoolExecutor

ARCHIVE = "https://vault.almalinux.org"
# The program is linked with these. The C++ library goes into it, so no system needs a new one.
BASE = """
BaseOS    glibc-2.28-236.el8_9.13.x86_64                                 372270ca0753bd9cf00db5aa854b7e0a6c513edf9cb9d1bceea8cec4796e0bbe
BaseOS    glibc-devel-2.28-236.el8_9.13.x86_64                           ba78eb42c3a83dec5efb4d70e23532c526a0820ccff8dee31ee783cfcd995185
BaseOS    glibc-headers-2.28-236.el8_9.13.x86_64                         06ca75b82882634be4d21163799b31a74a63328f46e462930cbd0c5f51840680
BaseOS    kernel-headers-4.18.0-513.9.1.el8_9.x86_64                     5e917ca21e7ae05c0707bfa568647fe6da3d05380eef85f6babbd39d9855ae6f
BaseOS    libxcrypt-devel-4.1.1-6.el8.x86_64                             c370e6338926c45830f0451be2666da2a2aafca18468d2a30304fc8f20736798
BaseOS    libgcc-8.5.0-20.el8.alma.x86_64                                96b966f233ac1ca338945476d66cdbebb6b0369d5202b5058e66aac7cb9ef093
AppStream gcc-toolset-13-gcc-13.1.1-4.3.el8.x86_64                       59772c8f63f8781095347bce8ebdc1c093cb790cbd7ea9e0222b615852e96057
AppStream gcc-toolset-13-libstdc++-devel-13.1.1-4.3.el8.x86_64           0940f320e3604a9b56b6187203fefcf03c9aae1af1c4d427ba7701ba66557d2d
"""
# SDL loads these while it runs, if the system has them. It is built with their headers and the names of their files, and linked with none.
DESKTOP = """
AppStream libX11-1.7.0-9.el9.x86_64                                      4c382abc012d0aac93d993591032165488c5f8798fb50accbdb25923831092a2
AppStream libX11-devel-1.7.0-9.el9.x86_64                                936e2724840d3d7592173cee97d9b5c03298907f00004a6adb0fe5f026dd5222
AppStream libX11-xcb-1.7.0-9.el9.x86_64                                  ffef859d9b686a279ce2f63df732f3fbf540d7fe9353104051bf9be49e5e2d68
AppStream libxcb-1.13.1-9.el9.x86_64                                     840ea71fb8beb52093e9f6d23dd0bc7de86f9d6da8c48888d766b0915cf1e1bc
AppStream libxcb-devel-1.13.1-9.el9.x86_64                               a8ddf344178807ceeaa95c3be81c17a7e4fcd0d87f4d48b22ac28e0795cc1433
AppStream libXau-1.0.9-8.el9.x86_64                                      ad207494161e9404e2a44b1907d605de54842d1b6897c82c475df3ed0ee9701b
AppStream libXau-devel-1.0.9-8.el9.x86_64                                7b5a26b773b698bb4aa0d4d96cd9817a18310d4fc18fc2fffecd17516b107058
AppStream libXext-1.3.4-8.el9.x86_64                                     5a75461ea9ddfb5b824c5ad676c29b5827fcc07c6cd9ba8df7013c0580a0d6bf
AppStream libXext-devel-1.3.4-8.el9.x86_64                               db434c35ceac43c1f6e2a8743d2dbfc2158d1e29a6bbd580f5d75ba56e5c3737
AppStream libXrandr-1.5.2-8.el9.x86_64                                   cda78338233611dcc467493288d7a6cf53843648eb8a6f33c7136a12cfb44bd7
AppStream libXrandr-devel-1.5.2-8.el9.x86_64                             78921da54516ca426cfc5e6d1453fb4cdd591324045e44d36757ce34bef93292
AppStream libXrender-0.9.10-16.el9.x86_64                                4b3d16e5dc07849a46aae58a8c496115c733643dbe66429bae8beedbbc2a4197
AppStream libXrender-devel-0.9.10-16.el9.x86_64                          35ffd6ff1e81c1fd10bbe307ea14eb6f246051d207360e9e23b66deda6b482ad
AppStream libXcursor-1.2.0-7.el9.x86_64                                  30395e230e66f25107bb08f94df56e97d48117027809316a191e96dbed5a972c
AppStream libXcursor-devel-1.2.0-7.el9.x86_64                            49a343b533bf8f5f03d74ae0857581d187acd197961e35e152ed501e0590b77d
AppStream libXi-1.7.10-8.el9.x86_64                                      99436f50794a9c98d63e5300652a08941a12d089cc5042f0d6d46d8cb5f5877b
AppStream libXi-devel-1.7.10-8.el9.x86_64                                40e829c408fca50e9d133220c130a75a7aee7aa68bca8326abd8f40f688868ad
AppStream libXfixes-5.0.3-16.el9.x86_64                                  6ab367d4063debd624ad001bf3b9bdf1a3afc2e5540077b1f4837f8ba83d5ab2
AppStream libXfixes-devel-5.0.3-16.el9.x86_64                            e6cfac267b9bf10f7ac38252fd734a2bf1cf830e1a3bf134a92528ffd12ccaa5
AppStream libXScrnSaver-1.2.3-10.el9.x86_64                              61725b4cc3119145a5dc53cad986c5b51632f05c29e33c9f4db3aa7a64b318f7
AppStream libXScrnSaver-devel-1.2.3-10.el9.x86_64                        a3d2ffe588f7b4da3af791f346a724369429da1f589555dbd3846e94cb221762
AppStream libXtst-1.2.3-16.el9.x86_64                                    8b0ff6884960fe0152680c326a9ef94ad234534b8a531e95cbaa6a1e29aa48a3
AppStream libXtst-devel-1.2.3-16.el9.x86_64                              aed9b696fa31a842864a63d55a532454ec40d886a3f3136dbbde90c675cf43fe
AppStream xorg-x11-proto-devel-2024.1-1.el9.noarch                       c29326d70614b62a36cca8b791650bd0b253e5bf76a5b8b82048aa0e83299b56
AppStream libxkbcommon-1.0.3-4.el9.x86_64                                b17bc08343f296522ae0d4bf6f362ed1f539292ff3a57bfc8db71ab281071850
AppStream libxkbcommon-devel-1.0.3-4.el9.x86_64                          e97f3e8fda3e2fe2bf94298b395d30895eb83b4b74279580df2749ec96378eec
AppStream libwayland-client-1.21.0-1.el9.x86_64                          8c08d9da5462a30a506a8d6714eddab540300edcec63017cd41920fb40ded06a
AppStream libwayland-cursor-1.21.0-1.el9.x86_64                          0ec81c89ce8a193c0e45c6274d04946f262cc75abd3730682d7615bdbfe72902
AppStream libwayland-egl-1.21.0-1.el9.x86_64                             00edefa2e09ad7bd6e289fff28431b43b54762c475e1e899f91e13c94b0f00d6
AppStream libwayland-server-1.21.0-1.el9.x86_64                          2872acf69e938d121f2414857dae9775c46f692a6f005454df113094ce681b8a
AppStream wayland-devel-1.21.0-1.el9.x86_64                              eb683f0be1e8aaf109a0b782ca634ad319415b18f5cb14f6d5c5f806769ef80a
BaseOS    libffi-3.4.2-8.el9.x86_64                                        1cf2d122e5c423681394c1bc599ee2281d2eafff5a3749842bc93c37db4bed5e
AppStream libffi-devel-3.4.2-8.el9.x86_64                                  483e4c58cb8af94143a0ff4b3e49b62cb7d6896766c8c0d9fe3659e68945b50e
AppStream libdecor-0.1.1-1.el9.x86_64                                    8a72609203cf9c55f226291093bc67325be4bad3538f1e3ce8431616c76d1063
CRB       libdecor-devel-0.1.1-1.el9.x86_64                              2815c7ddb821260e3e85d6b6094d147fc34c8f3da378ba0c810d57ca1f2a1009
AppStream libglvnd-1.3.4-1.el9.x86_64                                    eebe96f0650553577bc498ffb5dc13f0c2649f4c1715541a02adc1573fc8f19b
AppStream libglvnd-core-devel-1.3.4-1.el9.x86_64                         44f1b6390a726c331c75f46e11fc6c14d6f8ac15191f6ef1b90288d592f4d644
AppStream libglvnd-devel-1.3.4-1.el9.x86_64                              e13dc8638a2eba0a5bdb5cd91dc2b8c90fa2572559ec1a575052b539055a98af
AppStream libglvnd-egl-1.3.4-1.el9.x86_64                                69d32ec0cd0b02a2de3e671ffdf417d1e8c4ead16b4ce7378ec8acb5416e1b4f
AppStream libglvnd-gles-1.3.4-1.el9.x86_64                               f8c66004e6e68a64b2641b6e630175763ae89b697fe1f6d6de978eca7caa1891
AppStream libglvnd-glx-1.3.4-1.el9.x86_64                                14065128d7297f35be5a95d945a5a0ea53ca9baf1a0eef85128a42d08493ce66
AppStream libglvnd-opengl-1.3.4-1.el9.x86_64                             ce109dee5d69077b3bafa18863de2d57327b7a29d5dcbfa0a6896c956b9278e3
AppStream mesa-libEGL-devel-24.1.2-3.el9.alma.2.x86_64                   55fe2e1d2d76aedb72652e2d78188eb867658b79fda111877b533f695f0e6ffd
AppStream mesa-libGL-devel-24.1.2-3.el9.alma.2.x86_64                    d84272ef382bb978e028ea10dc4a6c51af419e9a4d4d33945956963a3e0525b8
AppStream alsa-lib-1.2.12-1.el9.x86_64                                   ab28085f61e9a6ee2073b1afa0fe366c994865775befbb810210a24ab8e5d160
AppStream alsa-lib-devel-1.2.12-1.el9.x86_64                             abc8c493f1f3ef4e364ef9390db00eacd45e9b3ee2c06c346a4ba62247fb098f
AppStream pulseaudio-libs-15.0-2.el9.x86_64                              35639e596d902b0e93769d7441503c820f460f2de9cc786eae4a948f06d25bf8
AppStream pulseaudio-libs-devel-15.0-2.el9.x86_64                        fe340b1f2d19977707b2f898ccbbf57a52549ec6c6e88fbcc07ac6780d8f37e9
AppStream pipewire-libs-1.0.1-1.el9.x86_64                               2eca57f68fc08ef96a0489ef49f306c457d67ab29b8fed01d0b02560bf286cdd
AppStream pipewire-devel-1.0.1-1.el9.x86_64                              d95141fa859e75474ea469342c36fb3883053d841a9b89a44f8e920b7b19331a
BaseOS    systemd-libs-252-46.el9_5.3.alma.1.x86_64                      efcdb3ec4db97d8839c6b0c3cc29c0c1cff077d82a05d4d1b578cf46ab95001b
AppStream systemd-devel-252-46.el9_5.3.alma.1.x86_64                     fb8ff5ff4a98547917d13568b118215fd88b594fd0c37b8dc96e46e8d23e1346
BaseOS    dbus-libs-1.12.20-8.el9.x86_64                                 4113248f231b84002e87ce15b021b9cf5dfce3a26539fd432f0c2af99f1c976e
AppStream dbus-devel-1.12.20-8.el9.x86_64                                076c8de5c48436ae46b965e62aa50c855ed56683de087d00a4f70c8607fd259a
BaseOS    libusbx-1.0.26-1.el9.x86_64                                    d8ddfd2b72839891bcfdf234f9c11828d1d6991ab11449ae3207a143aebdc631
AppStream libusbx-devel-1.0.26-1.el9.x86_64                              7f4155e7803422c8a450e19011879d1b0034fe3ffa11cbe7f439f1ad8d43d17f
"""


def get(entry):
    path, sha256 = entry
    url = f"{ARCHIVE}/{urllib.parse.quote(path)}"
    for attempt in range(5):
        try:
            with urllib.request.urlopen(url, timeout=120) as answer:
                data = answer.read()
            break
        except OSError as fault:
            if attempt == 4:
                sys.exit(f"linux_sysroot: {url} cannot be fetched: {fault}. Nothing is left behind; start again later.")
    if hashlib.sha256(data).hexdigest() != sha256:
        sys.exit(f"linux_sysroot: {url} has another SHA-256 than this script knows. It was thrown away.")
    return data


def packages(release, text):
    for line in text.split("\n"):
        if line.strip():
            repository, file, sha256 = line.split()
            yield f"{release}/{repository}/x86_64/os/Packages/{file}.rpm", sha256


def lead_inside(folder):
    """A link that begins with / must lead into the folder, not into this computer."""
    for path, folders, files in os.walk(folder):
        for name in folders + files:
            file = f"{path}/{name}"
            if os.path.islink(file) and os.readlink(file).startswith("/"):
                to = os.readlink(file)
                os.remove(file)
                os.symlink(os.path.relpath(folder + to, path), file)


def main():
    if len(sys.argv) != 2 or sys.argv[1].startswith("-"):
        sys.exit(__doc__)
    folder = os.path.abspath(sys.argv[1])
    if os.path.exists(folder):
        sys.exit(f"linux_sysroot: {folder} is there already. Give another folder, or delete it yourself.")
    wanted = [*packages("8.9", BASE), *packages("9.5", DESKTOP)]
    with ThreadPoolExecutor(4) as pool:
        files = list(pool.map(get, wanted))
    print(f"{len(files)} packages, {sum(map(len, files)) // 1000000} MB", flush=True)
    new = f"{folder}.{os.getpid()}"       # under its own name only when it is complete
    os.makedirs(f"{new}/usr")
    try:
        for name in ("bin", "lib", "lib64", "sbin"):        # as in both systems
            os.mkdir(f"{new}/usr/{name}")
            os.symlink(f"usr/{name}", f"{new}/{name}")
        for (path, _), data in zip(wanted, files):
            with open(f"{new}/package.rpm", "wb") as f:
                f.write(data)
            subprocess.run(["cmake", "-E", "tar", "xf", "package.rpm"], cwd=new, check=True)
        os.remove(f"{new}/package.rpm")
        lead_inside(new)
        with open(f"{new}/packages.txt", "w") as f:
            f.writelines(f"{path} {sha256}\n" for path, sha256 in wanted)
        os.rename(new, folder)
    except BaseException:
        subprocess.run(["chmod", "-R", "u+w", new])         # some folders of a package may not be written to
        shutil.rmtree(new)
        raise
    print(f"ready: {folder}")


main()
