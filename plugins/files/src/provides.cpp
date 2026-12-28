// The plugin: one image for every system that finds whether files are what is said.
import std;
import luban.oanet.files;
import openkal.plugin;

constinit openkal::plugin::provides<openanet::Criterion, luban::oanet::Files> files;
