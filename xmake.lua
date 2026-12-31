set_xmakever('3.0.1')
includes('lib/commonlibsse-ng')  -- own copy since 2.2.0: Skyrim 1.7 patches (see lib/README-commonlib-patch.md)

set_project('SkyrimMiningCompany')
set_version('2.2.1')
set_license('GPL-3.0')

set_languages('c++23')
set_warnings('allextra')
set_policy('package.requires_lock', true)
set_toolset('msvc', 'ninja')

add_rules('mode.debug', 'mode.releasedbg', 'mode.release')

target('SkyrimMiningCompany')
    add_deps('commonlibsse-ng')
    set_symbols('debug')
    local runtime = 'se_ae'
    if has_config('skyrim_ae') and not has_config('skyrim_se') then
        runtime = 'ae'
    elseif has_config('skyrim_se') and not has_config('skyrim_ae') then
        runtime = 'se'
    end
    add_rules('commonlibsse-ng.plugin', {
        name        = 'SkyrimMiningCompany',
        author      = 'LencevioX',
        description = 'Skyrim Mining Company - company simulation core and Prisma UI / Magelight UI overview.',
        runtime     = runtime
    })
    add_files('src/**.cpp')
    add_headerfiles('src/**.h')
    add_includedirs('src')
    set_pcxxheader('src/pch.h')
