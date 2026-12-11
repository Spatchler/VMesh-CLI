#include "VMesh/model.hpp"
#include "VMesh/voxelGrid.hpp"
#include "VMesh/octree.hpp"

#include <tasks.hpp>

#include <array>
#include <vector>
#include <iostream>
#include <ostream>
#include <fstream>

#include <boost/program_options.hpp>
#include <boost/tokenizer.hpp>

namespace po = boost::program_options;

std::string po::option_description::format_name() const {
  if (!m_short_name.empty()) {
    return m_long_names.empty()
      ? std::string("\e[32;1m").append(m_short_name).append("\e[0m\e[32;1m\e[0m")
      : std::string("\e[32;1m").append(m_short_name).append("\e[0m,\e[32;1m --").append(*m_long_names.begin()).append("\e[0m");
  }
  // return std::string("\e[32;1m--").append(*m_long_names.begin()).append("\e[0m");
  return std::string("\e[32;1m--").append(*m_long_names.begin()).append("\e[0m\e[32;1m\e[0m");
  /*                                                                          ^^^^^^^^^^^^^
     These are required to ensure there are always the same number of invisible characters so padding is correct */
}

void format_one(std::ostream& os, const po::option_description& opt, unsigned first_column_width, unsigned line_length) {
  std::stringstream ss;
  ss << "  " << opt.format_name() << ' ' << opt.format_parameter();
            
  // Don't use ss.rdbuf() since g++ 2.96 is buggy on it.
  os << ss.str();

  if (!opt.description().empty()) {
    if (ss.str().size() >= first_column_width) {
      os.put('\n'); // first column is too long, lets put description in new line
      for (unsigned pad = first_column_width; pad > 0; --pad)
        os.put(' ');
    } else {
      for(unsigned pad = 60 - static_cast<unsigned>(ss.str().size()) - 1; pad > 0; --pad)
        os.put(' ');
      os.put('-');
    }

    ss.str(std::string());
    // ss << "\n         " << opt.description() << "\n";
    // ss << opt.description();
    // os << "\n";
    // for(unsigned pad = 5; pad > 0; --pad)
      // os.put(' ');
    boost::tokenizer<boost::char_separator<char>> tok(opt.description(), boost::char_separator<char>(" ", "", boost::keep_empty_tokens));
    for(boost::tokenizer<boost::char_separator<char>>::iterator beg=tok.begin(); beg!=tok.end();++beg) {
      // if (ss.str().size() > 45) {
      if (ss.str().size() > 35) {
        ss << "\n";
        os << ss.str();
        for(unsigned pad = 38; pad > 0; --pad)
        // for(unsigned pad = 5; pad > 0; --pad)
          os.put(' ');
        ss.str(std::string());
      }
      ss << *beg << " ";
    }
    // os << opt.description();
    os << ss.str();
  }
}

void po::options_description::print(std::ostream& os, unsigned width) const {
  if (!m_caption.empty())
    os << "\e[34;1m" << m_caption << "\e[0m:\n";

  if (!width)
    width = get_option_column_width();

  /* The options formatting style is stolen from Subversion. */
  for (unsigned i = 0; i < m_options.size(); ++i) {
    if (belong_to_group[i])
      continue;

    const option_description& opt = *m_options[i];

    format_one(os, opt, width, m_line_length);

    os << "\n";
  }

  for (unsigned j = 0; j < groups.size(); ++j) {            
    os << "\n";
    groups[j]->print(os, width);
  }
}

int main(int argc, char** argv) {
  uint resolution, subdivisionlevel;
  bool isVerbose, isTribox, isPrintMetadata;
  VMesh::VoxelizationOptions voxelizationOptions;
  std::string in, out, outputFormat, palettePath, scaleMode, addColourDistanceStr;

  const std::string completedText {std::format("{}✓{} Complete", Tasks::getStyle(fg::green), Tasks::getStyle(fg::reset))};

  // ##############
  // - Parse args -
  // ##############

  po::options_description visibleOptions("Options", 100, 40);
  visibleOptions.add_options()
    ("help,h", "produce help message")
    ("verbose,v", po::bool_switch(&isVerbose), "verbose output (at the moment this option does nothing)")
    ("format,f", po::value<std::string>(&outputFormat), "specify output format (vmu, vmc, vm8, vm64)")
    ("palette,p", po::value<std::string>(&palettePath), "specify path to an existing palette to use rather than create one")
    ("resolution,r", po::value<uint>(&resolution)->default_value(128), "set voxel grid resolution")
    ("subdivision-level,l", po::value<uint>(&subdivisionlevel)->default_value(0), "set depth to generate initial subtrees before combining for out of core generation")
    ("binary,b", po::bool_switch(&voxelizationOptions.isBinary), "generate binary voxel data instead of coloured voxel data")
    ("scale-mode", po::value<std::string>(&scaleMode)->default_value("proportional"), "scaling mode (proportional, stretch, none)")
    ("colour-distance", po::value<std::string>(&addColourDistanceStr)->default_value("0.1"), "set the minimum euclidean distance between two normalized rgb colours that is required for a new colour to be added to the palette")
    ("metadata,m", po::bool_switch(&isPrintMetadata), "print file metadata")
    ("tribox", po::bool_switch(&isTribox), "use triangle box intersections instead of DDA voxelization, only supports binary data and slower, (at the moment this option does nothing)")
    ("matrixBarycentric", po::bool_switch(&voxelizationOptions.isMatrixBarycentric), "use inverse matrix method for barycentric coordinate calculation instead of the default which uses Cramer's rule")
  ;

  po::options_description hiddenOptions("Hidden");
  hiddenOptions.add_options()
    ("in", po::value<std::string>(&in), "input file path")
    ("out", po::value<std::string>(&out), "output file path dont specify to use input path as output")
  ;

  po::positional_options_description p;
  p.add("in", 1);
  p.add("out", 1);

  po::options_description options("Options", 100, 40);
  options.add(visibleOptions).add(hiddenOptions);

  po::variables_map vm;
  try {
    po::store(po::command_line_parser(argc, argv).options(options).positional(p).run(), vm);
  }
  catch (boost::wrapexcept<po::invalid_option_value>& pErr) {
    std::println("{}, use -h for help", pErr.what());
    return 1;
  }
  catch (boost::wrapexcept<po::unknown_option>& pErr) {
    std::println("{}, use -h for help", pErr.what());
    return 1;
  }
  po::notify(vm);
  
  // Help
  if (vm.count("help")) {
    std::println("\e[34;1mUsage\e[0m: \e[35;1mvmesh\e[39m [\e[32mOPTIONS\e[39m] [\e[32mSOURCE\e[39m] [\e[32mDEST\e[39m(optional)]\e[0m\n\nMesh voxelizer\n");
    std::cout << visibleOptions;
    return 0;
  }

  // Input path
  if (!vm.count("in")) {
    std::println("Missing input file path, use -h for help");
    return 1;
  }

  if (isPrintMetadata) {
    std::ifstream fin;
    fin.open(in, std::ios::binary | std::ios::in);
    // Format
    std::string str;
    std::getline(fin, str);
    if (str == "VMESHU") {
      VMesh::VoxelGridMetadata metadata;
      metadata.loadFromFile(fin);
      metadata.print();
    }
    else if (str == "VMESHC") {
      VMesh::CompressedVoxelGridMetadata metadata;
      metadata.loadFromFile(fin);
      metadata.print();
    }
    else if (str == "VMESH8") {
      VMesh::OctreeMetadata metadata;
      metadata.loadFromFile(fin);
      metadata.print();
    }
    else {
      std::println("File not recognised");
      return 0;
    }
    return 0;
  }

  // Output format
  if (!vm.count("out")) {
    size_t lastIndex = in.find_last_of(".");
    out = in.substr(0, lastIndex);
  }
  std::string paletteOut = out;
  paletteOut = paletteOut.append(".pal");
  if (outputFormat != "vmu" && outputFormat != "vmc" && outputFormat != "vm8" && outputFormat != "vm64") {
    std::println("Invalid output format, use -h for help");
    return 1;
  }

  // Is create palette
  voxelizationOptions.isCreatePalette = !vm.count("palette");

  // Colour distance
  try {
    voxelizationOptions.addColourDistance2 = boost::lexical_cast<float>(addColourDistanceStr);
    voxelizationOptions.addColourDistance2 *= voxelizationOptions.addColourDistance2;
  }
  catch (boost::bad_lexical_cast&) {
    std::println("Invalid colour distance, use -h for help");
    return 1;
  }

  // Scale mode
  if (scaleMode != "proportional" && scaleMode != "stretch" && scaleMode != "none") {
    std::println("Invalid scale mode, use -h for help");
    return 1;
  }

  if (scaleMode == "proportional") voxelizationOptions.scaleMode = VMesh::ScaleMode::proportional;
  else if (scaleMode == "stretch") voxelizationOptions.scaleMode = VMesh::ScaleMode::stretch;
  else if (scaleMode == "none") voxelizationOptions.scaleMode = VMesh::ScaleMode::none;

  // Temp
  if (outputFormat == "vm64") {
    std::println("64trees are not supported yet");
    return 1;
  }
  
  // Resolution
  if (outputFormat == "vm8" && (!resolution || resolution & (resolution - 1))) {
    std::println("Octree resolution has to be a power of 2");
    return 1;
  }

  // Subdivision level
  float logRes = std::log2f(resolution);
  if (subdivisionlevel > logRes) {
    std::println("Subdivision level has to be in range 0,log2(resolution)={} inclusive", logRes);
    return 1;
  }

  if ((subdivisionlevel != 0) && (outputFormat != "vm8")) {
    std::println("Out of core generation is currently only supported for octrees");
    return 1;
  }

  voxelizationOptions.isBinary = voxelizationOptions.isBinary || isTribox;

  // ############
  // - Generate -
  // ############

  // Check file magic number
  bool isConvertC = false, isConvertU = false, isConvertVox = false;
  std::ifstream fin;
  fin.open(in, std::ios::binary | std::ios::in);
  if (!fin.is_open()) throw std::invalid_argument("Could not open input file");
  // Magica voxel
  {
    uint32_t magicNumber;
    fin.read(reinterpret_cast<char*>(&magicNumber), 4);
    fin.seekg(0);
    isConvertVox = magicNumber == *reinterpret_cast<const uint32_t*>("VOX ");
  }
  // vmu
  if (!isConvertVox) {
    std::string str;
    std::getline(fin, str);
    isConvertU = str == "VMESHU";
    isConvertC = str == "VMESHC";
  }
  fin.close();

  // Print what is going on
  std::string outputFormatFull;
  if (outputFormat == "vmu") outputFormatFull = "uncompressed voxel data";
  else if (outputFormat == "vmc") outputFormatFull = "compressed voxel data";
  else if (outputFormat == "vm8") outputFormatFull = "sparse voxel octree";
  else if (outputFormat == "vm64") outputFormatFull = "sparse voxel 64tree";

  if (isConvertVox) std::println("Converting magica voxel file to {}", outputFormatFull);
  else if (isConvertU) std::println("Converting uncompressed voxel data to {}", outputFormatFull);
  else if (isConvertC) std::println("Converting compressed voxel data to {}", outputFormatFull);
  else std::println("Generating {} from 3d model", outputFormatFull);

  Tasks::TaskList taskList;
  taskList.begin();

  // Convert
  if (isConvertVox || isConvertU || isConvertC) {
    VMesh::VoxelGrid voxelGrid(resolution);
    // if (isBinary) voxelGrid.mPalette.addColour({1,1,1});
    if (isConvertVox) voxelGrid.loadFromVoxFile(in);
    else if (isConvertU) voxelGrid.loadFromFile(in);
    else voxelGrid.loadFromFileCompressed(in);

    if (isConvertVox) voxelGrid.mPalette->writeToFile(paletteOut);

    if (outputFormat == "vmu") {
      taskList.stop();
      voxelGrid.writeToFile(out);
      std::println("{}", completedText);
      std::println("Resolution: {}", voxelGrid.getResolution());
      if (isConvertVox) std::println("Pallete -> \e[1;3;4;33m{}\e[0m", paletteOut);
      std::println("Voxel data -> \e[1;3;4;33m{}.{}\e[0m", out, outputFormat);
      return 0;
    }
    if (outputFormat == "vmc") {
      std::atomic<uint64_t> voxelsComplete = 0;
      std::shared_ptr<Tasks::ProgressBarTask> compressionTask {std::make_shared<Tasks::ProgressBarTask>("Compressing", &voxelsComplete, voxelGrid.getVolume(), 30, 1)};
      taskList.addTask(compressionTask);
      compressionTask->begin();
      VMesh::CompressedVoxelData_t compressedData { voxelGrid.generateCompressedVoxelData(&voxelsComplete) };
      compressionTask->complete(true);
      taskList.stop();
      voxelGrid.writeToFileCompressed(out, compressedData);
      std::println("{}", completedText);
      std::println("Resolution: {}", voxelGrid.getResolution());
      if (isConvertVox) std::println("Pallete -> \e[1;3;4;33m{}\e[0m", paletteOut);
      std::println("Voxel data -> \e[1;3;4;33m{}.{}\e[0m", out, outputFormat);
      return 0;
    }

    for (resolution = 1; resolution < voxelGrid.getResolution(); resolution <<= 1) {}

    std::atomic<uint64_t> completedCount = 0;
    uint64_t total = std::log2f(resolution) * resolution * resolution * resolution;
    std::shared_ptr<Tasks::ProgressBarTask> octreeTask {std::make_shared<Tasks::ProgressBarTask>("Generating SVO", &completedCount, total, 30, 7)};
    taskList.addTask(octreeTask);
    octreeTask->begin();
    VMesh::OctreeNodePalette nodePalette(voxelGrid.mPalette->size());
    VMesh::Octree svo(voxelGrid, &nodePalette, &completedCount);
    octreeTask->complete(true);

    std::vector<std::array<uint32_t, 8>> indices;
    std::shared_ptr<Tasks::SpinnerTask> generateIndicesTask {std::make_shared<Tasks::SpinnerTask>("Generating indices")};
    taskList.addTask(generateIndicesTask);
    generateIndicesTask->begin();
    indices = svo.generateIndices();
    generateIndicesTask->complete(true);
    svo.write(out, indices);

    taskList.stop();

    std::println("{}", completedText);
    std::println("Resolution: {}", voxelGrid.getResolution());
    if (isConvertVox) std::println("Pallete -> \e[1;3;4;33m{}\e[0m", paletteOut);
    std::println("Voxel data -> \e[1;3;4;33m{}.{}\e[0m", out, outputFormat);

    return 0;
  }

  // Load model
  VMesh::Model model;
  std::shared_ptr<Tasks::SpinnerTask> loadingModelTask {std::make_shared<Tasks::SpinnerTask>("Loading model")};
  taskList.addTask(loadingModelTask);
  loadingModelTask->begin();
  model.load(in);
  loadingModelTask->complete(true);

  // Generate
  if (outputFormat == "vm8") {
    // uint subdivisionSize = resolution >> subdivisionlevel;
    // uint numSubdivisions = resolution / subdivisionSize;
    // numSubdivisions = numSubdivisions * numSubdivisions * numSubdivisions;
    // uint subdimensions = 1 << subdivisionlevel;
    //
    // std::chrono::duration<double> totalVoxelizationTime, totalOctreeGenerationTime, temp;
    //
    // VMesh::VoxelGrid grid(subdivisionSize);
    // if (isTribox || voxelizationOptions.isBinary) grid.mPalette.addColour({1,1,1});
    // if (!voxelizationOptions.isCreatePalette) grid.mPalette.readFromFile(palettePath);
    // if (isVerbose) grid.setLogStream(&std::cout);
    //
    // std::shared_ptr<Tasks::SpinnerTask> subdivisionTask {std::make_shared<Tasks::SpinnerTask>(std::format("Subdivision: 0/{}", numSubdivisions))};
    // std::shared_ptr<Tasks::ProgressBarTask> voxelizingTask {std::make_shared<Tasks::ProgressBarTask>("Voxelizing", nullptr, 0, 30, 1)};
    // std::shared_ptr<Tasks::ProgressBarTask> octreeTask {std::make_shared<Tasks::ProgressBarTask>("Generating SVO", nullptr, 0, 30, 7)};
    // subdivisionTask->addSubTask(voxelizingTask);
    // subdivisionTask->addSubTask(octreeTask);
    // taskList.addTask(subdivisionTask);
    //
    // VMesh::OctreeNodePalette nodePalette(voxelizationOptions.isCreatePalette ? 255 : grid.mPalette.size()); 
    // VMesh::Octree parentSVO(resolution, &nodePalette);
    //
    // uint subdivision = 0;
    // for (glm::uvec3 o(0); o.x < subdimensions; ++o.x) for (o.y = 0; o.y < subdimensions; ++o.y) for (o.z = 0; o.z < subdimensions; ++o.z, ++subdivision) {
    //   VMesh::Timer t;
    //   subdivisionTask->setName(std::format("Subdivision: {}/{}", subdivision+1, numSubdivisions));
    //   subdivisionTask->reset();
    //   voxelizingTask->reset();
    //   octreeTask->reset();
    //   subdivisionTask->begin();
    //
    //   grid.clear();
    //   glm::uvec3 origin(o.x * subdivisionSize, o.y * subdivisionSize, o.z * subdivisionSize);
    //   grid.setOrigin(origin);
    //
    //   std::atomic<uint64_t> trisComplete = 0;
    //
    //   voxelizingTask->setCounter(&trisComplete);
    //   voxelizingTask->setTotal(model.getTriCount());
    //   voxelizingTask->begin();
    //   if (!isTribox) grid.DDAvoxelizeModel(model, &trisComplete, voxelizationOptions);
    //   else           grid.IntersectVoxelizeModel(model, &trisComplete);
    //   voxelizingTask->complete(true);
    //
    //   temp = t.getTime();
    //   totalVoxelizationTime += temp;
    //
    //   if (!grid.getVoxelCount()) {
    //     octreeTask->begin();
    //     octreeTask->complete(true);
    //     subdivisionTask->complete(true);
    //     continue;
    //   }
    //
    //   grid.setOrigin();
    //
    //   std::atomic<uint64_t> completedCount = 0;
    //   uint64_t total = grid.getMaxDepth() * grid.getVolume();
    //   octreeTask->setCounter(&completedCount);
    //   octreeTask->setTotal(total);
    //   octreeTask->begin();
    //   VMesh::Octree svo(grid, &nodePalette, &completedCount);
    //   parentSVO.attach(svo, origin);
    //   octreeTask->complete(true);
    //
    //   totalOctreeGenerationTime += t.getTime() - temp;
    //
    //   subdivisionTask->complete(true);
    // }

    std::shared_ptr<VMesh::Palette> palette {std::make_shared<VMesh::Palette>()};
    if (!voxelizationOptions.isCreatePalette) palette->readFromFile(palettePath);
    else if (voxelizationOptions.isBinary) palette->addColour({1,1,1});

    std::shared_ptr<Tasks::Task> octreeTask {std::make_shared<Tasks::Task>("Generating octree")};
    taskList.addTask(octreeTask);
    VMesh::Octree octree{model, resolution, subdivisionlevel, voxelizationOptions, palette, octreeTask};
    octreeTask->complete(true);

    if (voxelizationOptions.isCreatePalette) {
      if (palette->size() > 255) throw std::runtime_error("Max palette size is 255, try increasing colour-distance");
      palette->writeToFile(paletteOut);
    }

    std::vector<std::array<uint32_t, 8>> indices;
    std::shared_ptr<Tasks::SpinnerTask> generateIndicesTask {std::make_shared<Tasks::SpinnerTask>("Generating indices")};
    taskList.addTask(generateIndicesTask);
    generateIndicesTask->begin();
    indices = octree.generateIndices();
    generateIndicesTask->complete(true);
    octree.write(out, indices);

    taskList.stop();
    std::println("{}", completedText);
 
    // std::println("Total voxelization time: {}", totalVoxelizationTime);
    // std::println("Total octree generation time: {}", totalOctreeGenerationTime);
    std::println("Palette size: {}", palette->size());
    std::println("Palette -> \e[1;3;4;33m{}\e[0m", paletteOut);
    std::println("Octree -> \e[1;3;4;33m{}.vm8\e[0m", out);
    model.release();
    return 0;
  }

  // Set log stream
  VMesh::VoxelGrid voxelGrid(resolution);

  if (isVerbose) voxelGrid.setLogStream(&std::cout);
  if (isTribox || voxelizationOptions.isBinary) voxelGrid.mPalette->addColour({1,1,1});
  if (!voxelizationOptions.isCreatePalette) voxelGrid.mPalette->readFromFile(palettePath);

  // Voxelize
  std::atomic<uint64_t> trisComplete = 0;
  std::shared_ptr<Tasks::ProgressBarTask> voxelizingTask {std::make_shared<Tasks::ProgressBarTask>("Voxelizing", &trisComplete, model.getTriCount(), 30, 1)};
  taskList.addTask(voxelizingTask);
  voxelizingTask->begin();
  if (!isTribox) voxelGrid.DDAvoxelizeModel(model, &trisComplete, voxelizationOptions);
  else voxelGrid.IntersectVoxelizeModel(model, &trisComplete);
  voxelizingTask->complete(true);

  if (voxelizationOptions.isCreatePalette) voxelGrid.mPalette->writeToFile(paletteOut);

  if (outputFormat == "vmu") voxelGrid.writeToFile(out);
  else {
    std::atomic<uint64_t> voxelsComplete = 0;
    std::shared_ptr<Tasks::ProgressBarTask> compressionTask {std::make_shared<Tasks::ProgressBarTask>("Compressing", &voxelsComplete, voxelGrid.getVolume(), 30, 1)};
    taskList.addTask(compressionTask);
    compressionTask->begin();
    VMesh::CompressedVoxelData_t compressedData { voxelGrid.generateCompressedVoxelData(&voxelsComplete) };
    compressionTask->complete(true);
    voxelGrid.writeToFileCompressed(out, compressedData);
  }

  taskList.stop();
  std::println("{}", completedText);
  std::println("Pallete -> \e[1;3;4;33m{}\e[0m", paletteOut);
  std::println("Voxel data -> \e[1;3;4;33m{}.{}\e[0m", out, outputFormat);
  model.release();
  return 0;
}

