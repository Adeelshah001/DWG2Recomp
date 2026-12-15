"""Maintainer helper: copy a pinned SDK and apply host/portable source patches.

Players do not run this script and need no Python, Git, CMake or Visual Studio.
"""
from pathlib import Path
import argparse,subprocess,shutil,importlib.util,json

def main():
 p=argparse.ArgumentParser();p.add_argument('--sdk-source',type=Path,required=True);p.add_argument('--output',type=Path,required=True);args=p.parse_args()
 repo=Path(__file__).resolve().parents[1];sdk=args.sdk_source.resolve();out=args.output.resolve()
 if out.exists() or out.is_relative_to(sdk) or out.is_relative_to(repo):raise ValueError('Choose a new private output directory outside both source trees')
 expected=json.loads((repo/'config/compiler.json').read_text())['sdkRevision']
 actual=subprocess.check_output(['git','-C',str(sdk),'rev-parse','HEAD'],text=True).strip()
 if actual!=expected:raise ValueError('SDK revision differs from the pinned recipe')
 shutil.copytree(sdk,out,ignore=shutil.ignore_patterns('.git','out','build','__pycache__'))
 spec=importlib.util.spec_from_file_location('local_build',repo/'scripts/build-local.py');m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
 patches=[*sorted((repo/'src').glob('*.patch')),*sorted((repo/'src/portable-sdk').glob('*.patch'))]
 for patch in patches:
  text=patch.read_text();relative=text.splitlines()[1][6:];target=out/relative
  if not target.resolve().is_relative_to(out):raise ValueError('Patch path escapes SDK copy')
  target.parent.mkdir(parents=True,exist_ok=True)
  target.write_text(m.apply_patch(target.read_text() if target.exists() else '',text))
 for name in ['video_control.h','fps_overlay.h','player_settings.h','player_control_settings.h','fov_visibility.h','fov_effects.h','automatic_save.h','camera_refresh.h','fractional_msaa_bytecode.h','fractional_depth_msaa_bytecode.h','runtime_pause.h','guest_pause.h','input_config.h','input_host.h','input_ui.h','window_controls.h','window_title.h','build_version.h','display_preferences.h','fullscreen_edge.h','update_input_gate.h','dwg2_metrics.h','resolution_control.h','resolved_ranges.h','d3d12_live_resolution.inc','xma_synchronization.h','trace.h','prompt_control.h','prompt_packs.h','prompt_packs_data.h','keyboard_art.h','ui_atlas.h','input_art.h','input_art_decode.h','ui_atlas_fingerprints.h','ui_2d_fingerprints.h','d3d12_ui_atlas.inc','render_scale.h','scene_scale.h','d3d12_fractional_texture.inc','d3d12_fractional_resolve.inc','fractional_texture_load_bytecode.h','camera_control.h','fov_ui.h','startup_load.h','game_ui_assets.h','recomp_menu_l10n.h','recomp_menu_state.h','recomp_menu_audio.h','recomp_menu_layout.h','recomp_menu_renderer.h','voice_control.h','resolve_downscale_bytecode.h']:
  shutil.copyfile(repo/'src'/name,out/'include'/name)
 for name in ('achievement_progress.h','achievement_recovery.h','region_addrs.h','hd_texture_pack.h','zstddeclib.inc','hooks.h','fixed60.h','affinity_hooks.inc','pc_storage_text.h','pc_storage_text.inc','reciprocal_friendship.h','save_write_guard.inc','startup_notice.inc','startup_notice_policy.h','title_quit.inc','title_quit_state.h'):
  shutil.copyfile(repo/'src'/name,out/'include'/name)
 shutil.copytree(repo/'src',out/'dwg2-host/src')
 print('Patched private SDK:',out)

if __name__=='__main__':main()
