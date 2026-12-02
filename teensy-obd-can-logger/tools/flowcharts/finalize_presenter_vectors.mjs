import path from 'node:path';
import {fileURLToPath,pathToFileURL} from 'node:url';
const root=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'../..');
const skill=process.argv[2],python=process.argv[3];
process.env.RUNTIME_NODE_MODULES=path.resolve(path.dirname(python),'../node/node_modules');
const {finalizePresentation}=await import(pathToFileURL(path.join(skill,'container_tools/artifact_tool_utils.mjs')));
const result=await finalizePresentation({
 workspaceDir:root,
 candidatePath:path.join(root,'build/flowchart-edit-dec02/presenter-native-draft.pptx'),
 finalPath:path.join(root,'docs/flowcharts/presenter-revision-2026-12-02/SkiDrive_Flowcharts_Editable.pptx'),
 pythonExecutable:python,
 integrityValidatorPath:path.join(skill,'container_tools/inspect_presentation_package_integrity.py'),
 layoutValidatorPath:path.join(skill,'container_tools/inspect_presentation_layout_geometry.py'),
 layoutArgs:['--expected-slide-size-emu','9753600,7315200','--validate-bullet-geometry','--cover-role','none'],
 coverOmissionRequestQuote:'Ok dont redesign just edit it',
 explicitTotalSlideCount:41,
 fontPolicy:{basis:'reference',families:['Arial'],
   referencePath:path.resolve(root,'../teensy-obd-sd-logger/docs/SkiDrive — Complete Firmware Code Flowcharts.pdf'),
   referenceSha256:'176256525b9c0b7993d7a94a53e07a48dccef9f9f44569d40e7effbc59bbc36c'},
 verifyArtifactToolImport:true,
 receiptPath:path.join(root,'build/flowchart-edit-dec02/pptx-validation-editable.json')
});
console.log(JSON.stringify(result));
